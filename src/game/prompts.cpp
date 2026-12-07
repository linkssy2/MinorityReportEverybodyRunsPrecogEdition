#include "../common/pc_controls.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <cstring>
#include <array>

bool MinorityMenuPresentationOwner(uint8_t* base, uint32_t& ui);

namespace {
template<class T> bool Read(uint8_t* base, uint32_t address, T& value) {
    if (!address || address > UINT32_MAX - (sizeof(T) - 1)) return false;
    const uint32_t end = address + sizeof(T) - 1;
    for (uint32_t page = address & ~(mem::kPage - 1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page == (end & ~(mem::kPage - 1))) break;
        page += mem::kPage;
    }
    std::memcpy(&value, base + address, sizeof(value));
    return true;
}
template<class T> bool Field(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && Read(base, object + offset, value);
}
}

bool MinorityInputPrompt(X86Context& ctx, uint8_t* base) {
    // Original1CDB50 receives normalized icon bounds, depth, abstract button and
    // alpha. A true result uses its existing RET1C before any native prologue.
    uint32_t caller = 0, code = 0, alpha = 0, ui = 0, pool = 0, action = 0;
    float x = 0, y = 0, w = 0, h = 0;
    if (!Read(base, ctx.esp, caller) || (caller != 0x1b4aaf && caller != 0x1cdea9) ||
        !Field(base, ctx.esp, 0x18, code) || code > 3 ||
        !MinorityMenuPresentationOwner(base, ui) || !Field(base, ui, 0xae8, pool) || pool != ctx.ecx) return false;
    if (caller == 0x1b4aaf) {
        uint32_t index = 0; char move = 0;
        // The native combo decoder retains Q/S/G, before resolving a physical
        // button through the current retail preset. Never reinterpret prose.
        if (ctx.esi != ui || !Field(base, ctx.esp, 0x60, index) || index >= 4 ||
            !Field(base, ctx.ebx, index, move)) return false;
        if (move == 'Q') action = 15;
        else if (move == 'G') action = 9;
        else if (move == 'S' && code <= 1) action = 22;
        else return false;
    } else {
        uint32_t vtable = 0, source_pool = 0, begin = 0, end = 0, glyph = 0, actual = 0;
        uint8_t visible = 0;
        if (!Read(base, ctx.esi, vtable) || vtable != 0x28f940 ||
            !Field(base, ctx.esi, 4, visible) || !visible ||
            !Field(base, ctx.esi, 0x3c, source_pool) || source_pool != pool ||
            !Field(base, ctx.esi, 0x40, begin) || !Field(base, ctx.esi, 0x44, end) ||
            !begin || end < begin || (end - begin) % 4 || end - begin > 128 * 4 ||
            ctx.edi >= (end - begin) / 4 || !Field(base, begin, ctx.edi * 4, glyph) || glyph != ctx.eax ||
            !Read(base, glyph, actual) || actual != code) return false;
        // Parsed menu #A#/#B#/#X#/#Y# tokens retain native menu-button meaning.
        constexpr uint32_t menu_action[] = {11, 10, 9, 8};
        action = menu_action[code];
    }
    return Field(base, ctx.esp, 4, x) && Field(base, ctx.esp, 8, y) &&
        Field(base, ctx.esp, 0xc, w) && Field(base, ctx.esp, 0x10, h) &&
        Field(base, ctx.esp, 0x1c, alpha) && alpha <= 255 &&
        pc::QueueInputPrompt(action, x, y, w, h, uint8_t(alpha), 3-code);
}

bool MinorityPcDialogIcon(X86Context& ctx, uint8_t* base) {
    uint32_t ui = 0, pool = 0, vtable = 0, texture = 0;
    uint8_t visible = 0;
    std::array<uint32_t, 4> uv{};
    if (!MinorityMenuPresentationOwner(base, ui) || !Field(base, ui, 0xae8, pool) ||
        !Read(base, ctx.ecx, vtable) || vtable != 0x28f8c8 ||
        !Field(base, ctx.ecx, 4, visible) || !visible ||
        !Field(base, ctx.ecx, 0x8c, texture) || !texture || !Field(base, ctx.ecx, 0x90, uv)) return false;
    //1D0180 registers the cloned #cross#/#circle# icon as a nonselectable
    // active-dialog child. Match both texture and UVs against the native pool.
    bool child = false;
    for (uint32_t offset : {0xaf4u, 0x53cu, 0x4fcu}) {
        uint32_t dialog = 0, begin = 0, end = 0;
        uint8_t active = 0;
        if (!Field(base, ui, offset, dialog) || !Read(base, dialog, vtable) || vtable != 0x28f988 ||
            !Field(base, dialog, 4, active) || !active || !Field(base, dialog, 0x2c, begin) ||
            !Field(base, dialog, 0x30, end) || !begin || end < begin || (end - begin) % 4 || end - begin > 128 * 4) continue;
        for (uint32_t at = begin; at < end; at += 4) {
            uint32_t choice = 0, widget = 0; uint8_t selectable = 0;
            if (!Read(base, at, choice) || !Read(base, choice, widget) || !Field(base, choice, 0xc, selectable)) return false;
            if (widget == ctx.ecx && !selectable) { child = true; break; }
        }
        if (child) break;
    }
    if (!child) return false;
    for (uint32_t code = 0; code < 4; ++code) {
        uint32_t original = 0, original_texture = 0; std::array<uint32_t, 4> original_uv{};
        if (!Field(base, pool, code * 0x320, original) || !Read(base, original, vtable) || vtable != 0x28f8c8 ||
            !Field(base, original, 0x8c, original_texture) || original_texture != texture ||
            !Field(base, original, 0x90, original_uv) || original_uv != uv) continue;
        float x = 0, y = 0, w = 0, h = 0; uint8_t alpha = 0;
        constexpr uint32_t menu_action[] = {11, 10, 9, 8};
        return Field(base, ctx.ecx, 8, w) && Field(base, ctx.ecx, 0xc, h) &&
            Field(base, ctx.ecx, 0x10, x) && Field(base, ctx.ecx, 0x14, y) &&
            Field(base, ctx.ecx, 0xa3, alpha) && pc::QueueInputPrompt(menu_action[code], x, y, w, h, alpha);
    }
    return false;
}

bool MinorityPcTutorial(X86Context& original, uint8_t* base) {
    // Match complete known instruction strings at the native text renderer,
    // including gameplay HUD widgets. No menu/input ownership is granted here.
    static thread_local bool drawing = false;
    uint32_t vtable = 0, source = 0, font = 0, input = 0, strong = UINT32_MAX;
    uint32_t draw_button = UINT32_MAX, fire_button = UINT32_MAX;
    int16_t length = 0;
    uint8_t visible = 0;
    if (drawing || !Read(base, original.ecx, vtable) || vtable != 0x28f940 ||
        !Field(base, original.ecx, 4, visible) || !visible ||
        !Field(base, original.ecx, 0x1c, font) || !font ||
        !Field(base, original.ecx, 0x20, source) || !Read(base, source, length) || length <= 0 || length > 1023) return false;
    std::array<char, 1024> text{};
    for (uint32_t i = 0; i <= uint32_t(length); ++i)
        if (!Field(base, source, 4 + i, text[i])) return false;
    if (text[length] || std::strlen(text.data()) != size_t(length)) return false;
    if (Read(base, 0x2dc084, input)) {
        if (Field(base, input, 0x20, strong))
            strong = strong == 1 ? 10 : strong == 0 ? 11 : UINT32_MAX;
        Field(base, input, 0x28, draw_button);
        Field(base, input, 0x18, fire_button);
    }
    std::string replacement;
    if (!pc::FormatInstruction({text.data(), size_t(length)}, strong, replacement, draw_button, fire_button) || replacement.size() > 1023) return false;

    std::array<uint8_t, 8192> saved{};
    std::array<uint8_t, 0x74> widget{};
    if (original.esp < saved.size() || !Read(base, original.esp - saved.size(), saved) ||
        !Read(base, original.ecx, widget)) return false;
    const uint32_t scratch = original.esp - saved.size(), call_sp = scratch + 4096;
    const uint32_t clone = scratch + 4608, characters = scratch + 4800;
    struct Restore {
        uint8_t* destination;
        const std::array<uint8_t, 8192>& bytes;
        bool& drawing;
        ~Restore() { std::memcpy(destination, bytes.data(), bytes.size()); drawing = false; }
    } restore{base + scratch, saved, drawing};
    std::memcpy(base + clone, widget.data(), widget.size());
    // The clone borrows presentation fields, but owns only its fresh native
    // string and line/icon vectors. 1CEA40 releases precisely these fields.
    for (uint32_t offset : {0x20u, 0x24u, 0x28u, 0x2cu, 0x40u, 0x44u, 0x48u})
        std::memset(base + clone + offset, 0, 4);
    std::memcpy(base + characters, replacement.c_str(), replacement.size() + 1);
    X86Context call;
    std::memcpy(&call, &original, sizeof(call));
    const auto invoke = [&](uint32_t address, uint32_t receiver, std::initializer_list<uint32_t> args) {
        call.ecx = receiver; call.esp = call_sp;
        for (auto arg = args.end(); arg != args.begin();) {
            call.esp -= 4; const uint32_t value = *--arg;
            std::memcpy(base + call.esp, &value, 4);
        }
        call.esp -= 4;
        constexpr uint32_t return_marker = 0xfffffff0u;
        std::memcpy(base + call.esp, &return_marker, 4);
        x86_icall(call, base, address);
    };
    drawing = true;
    invoke(0xb0be0, clone + 0x20, {characters});
    invoke(0x1cec30, clone, {0}); // Original wrapping, alignment, font and line layout.
    invoke(0x1cdd30, clone, {}); // One original draw; recursion keeps this call native.
    invoke(0x1cea40, clone, {}); // Original text-widget destructor, without deleting stack storage.
    return true; // Existing bare RET; caller CPU and persistent widget are untouched.
}
