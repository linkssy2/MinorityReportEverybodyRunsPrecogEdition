#include "../common/pc_controls.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <array>
#include <cmath>
#include <cstring>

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
bool Vtable(uint8_t* base, uint32_t object, uint32_t expected) {
    uint32_t actual = 0;
    return Read(base, object, actual) && actual == expected;
}
bool Inactive(uint8_t* base, uint32_t ui, uint32_t offset) {
    uint32_t object = 0; uint8_t active = 0;
    return Field(base, ui, offset, object) && Field(base, object, 4, active) && !active;
}
bool StorageDialog(uint8_t* base, uint32_t ui, uint32_t& dialog) {
    uint32_t storage = 0; uint8_t active = 0, interactive = 0;
    return Field(base, ui, 0x53c, dialog) && Vtable(base, dialog, 0x28f988) &&
        Field(base, dialog, 4, active) && active && Read(base, 0x2ef6e0, storage) &&
        Field(base, storage, 0x414c, interactive) && interactive;
}
bool Owner(uint8_t* base, uint32_t ui, uint32_t& page, bool allow_settings = false, bool allow_storage = false) {
    uint32_t manager = 0, outer = 0, flow = 0, actual_ui = 0;
    uint8_t enabled = 0, alternate = 0;
    if ((!allow_settings && pc::SettingsOpen()) || !Field(base, ui, 0x574, enabled) || !enabled ||
        !Field(base, ui, 0x548, page) || !Vtable(base, page, 0x28f724) ||
        !Read(base, 0x2df858, manager) || !Read(base, manager, outer) ||
        !Inactive(base, ui, 0xaf4)) return false;
    uint32_t storage_dialog = 0;
    if (!Inactive(base, ui, 0x53c) && !(allow_storage && StorageDialog(base, ui, storage_dialog))) return false;
    if (outer == 1) {
        uint32_t phase = 0, frontend = 0;
        return Field(base, manager, 8, flow) && Vtable(base, flow, 0x2896bc) &&
            Read(base, 0x2bce5c, phase) && (phase == UINT32_MAX || phase == 1) &&
            Read(base, 0x2ef7b8, alternate) && !alternate &&
            Read(base, 0x2ef7b4, frontend) && Read(base, frontend, actual_ui) && actual_ui == ui;
    }
    uint32_t state = 0, pause = 0; uint8_t flags = 0;
    if (!(outer == 3 && Field(base, manager, 0x10, flow) && Vtable(base, flow, 0x2896e4) &&
        Field(base, flow, 0x16, flags) && !(flags & 2) &&
        Field(base, flow, 0xc, state) && Field(base, flow, 0x34, actual_ui) && actual_ui == ui)) return false;
    if (state == 0xf) {
        uint32_t results = 0, panel = 0, id = 0, panel_id = 0, ui_state = 0;
        return Field(base, manager, 0x40, results) && Vtable(base, results, 0x28967c) &&
            Field(base, ui, 0x56c, ui_state) && ui_state == 4 && Field(base, page, 8, id) && id == 0x3f &&
            Field(base, ui, 0xabc, panel) && Vtable(base, panel, 0x28f720) &&
            Field(base, panel, 8, panel_id) && panel_id >= 0x40 && panel_id <= 0x43;
    }
    uint32_t page_id = 0;
    // Pause entry runs its first UI update before the gameplay flow publishes state5.
    const bool entering_pause = allow_settings && state == 3 && Field(base, page, 8, page_id) && page_id == 0x31;
    return (state == 5 || entering_pause) && Field(base, manager, 0x18, pause) && Vtable(base, pause, 0x289640) &&
        Read(base, 0x2ef8b0, alternate) && !alternate &&
        Field(base, flow, 0x34, actual_ui) && actual_ui == ui;
}
bool Viewport(uint8_t* base) {
    float w = 0, h = 0, x = 0, y = 0;
    return Read(base, 0x2bdd04, w) && w == 640.0f && Read(base, 0x2bdd08, h) && h == 480.0f &&
        Read(base, 0x2efa84, x) && x == 0 && Read(base, 0x2efa88, y) && y == 0;
}
struct Rect {
    float w, h, x, y;
    bool Contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }
};
bool Bounds(uint8_t* base, uint32_t widget, uint32_t vtable, Rect& rect) {
    uint8_t visible = 0;
    if (!(Vtable(base, widget, vtable) && Field(base, widget, 4, visible) && visible &&
        Field(base, widget, 8, rect) && std::isfinite(rect.w) && std::isfinite(rect.h) &&
        std::isfinite(rect.x) && std::isfinite(rect.y))) return false;
    // The native left arrow uses a negative width to mirror its texture.
    if (vtable == 0x28f8c8) {
        if (rect.w < 0) { rect.x += rect.w; rect.w = -rect.w; }
        if (rect.h < 0) { rect.y += rect.h; rect.h = -rect.h; }
    }
    return rect.w > 0 && rect.w <= 1 && rect.h > 0 && rect.h <= 1 && rect.x >= 0 && rect.y >= 0 &&
        rect.x + rect.w <= 1.001f && rect.y + rect.h <= 1.001f;
}
bool Point(const pc::MenuPointer& event, float& x, float& y) {
    x = event.select ? event.select_x : event.x;
    y = event.select ? event.select_y : event.y;
    return (event.select || event.moved) && std::isfinite(x) && std::isfinite(y) &&
        x >= 0 && x <= 1 && y >= 0 && y <= 1;
}
uint32_t FooterAction(uint8_t* base, uint32_t ui, float x, float y, bool results = false) {
    uint32_t count = 0;
    uint32_t fallback = UINT32_MAX;
    if (!Field(base, ui, 0xc4, count) || count > 5) return UINT32_MAX;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t code = 0, widget = 0; Rect rect{};
        if (!Field(base, ui, 0x9c + i * 8, code) || !Field(base, ui, 0xa0 + i * 8, widget)) return UINT32_MAX;
        if ((code == 2 || code == 3 || (results && code == 1)) && Bounds(base, widget, 0x28f940, rect)) {
            if (results && code == 3) fallback = 6;
            if (rect.Contains(x, y))
                return code == 3 ? 6 : code == 2 ? 7 : 2; // Original footer builder 1ABBC0.
        }
    }
    return fallback;
}
bool SelectDialog(X86Context& original, uint8_t* base, uint32_t dialog, uint32_t selected) {
    std::array<uint32_t, 2> saved{};
    if (original.esp < 8 || !Read(base, original.esp - 8, saved)) return false;
    // Original thiscall adjusts both text scales/colors and reruns native layout.
    // Preserve the caller's registers and the two temporary outgoing words.
    X86Context call;
    std::memcpy(&call, &original, sizeof(call));
    call.ecx = dialog; call.esp -= 8;
    constexpr uint32_t marker = 0xfffffff0u;
    std::memcpy(base + call.esp, &marker, 4);
    std::memcpy(base + call.esp + 4, &selected, 4);
    x86_icall(call, base, 0x1d0650);
    std::memcpy(base + original.esp - 8, saved.data(), sizeof(saved));
    return true;
}
} // namespace

void MinorityMenuPromptRender(X86Context& ctx, uint8_t*) {
    // Original UI render entry: fades still draw, while teardown never presents the queued footer.
    pc::RenderMenuPrompts(ctx.ecx);
}

bool MinorityMenuPromptIcon(X86Context& ctx, uint8_t* base) {
    // 1C0C68: omit only this icon enqueue; 1C0C8E retains original label layout.
    const uint32_t ui = ctx.ebp, slot = ctx.edi;
    if (slot == 0) pc::ClearMenuPrompts(); // A new batch invalidates cached geometry even if its owner is rejected.
    uint32_t page = 0, modal = 0, count = 0, code = 0, dialog = 0, state = 0;
    uint8_t active = 0;
    if (!Owner(base, ui, page, true, true) || !Field(base, ui, 0xc4, count) || !count || count > 5 || slot >= count ||
        ui > UINT32_MAX - (0xa0 + slot * 8) || ctx.esi != ui + 0xa0 + slot * 8 ||
        !Field(base, ui, 0x9c + slot * 8, code) || code != ctx.eax || code < 1 || code > 3 ||
        !Field(base, ui, 0xabc, modal) || !Field(base, ui, 0x56c, state) || !Field(base, ui, 0x4fc, dialog) ||
        !Field(base, dialog, 4, active)) return false;
    if (state == 1) modal = 0; // Native panel Back retains ABC after returning to the list.
    if (active) modal = dialog;
    uint32_t storage_dialog = 0;
    if (StorageDialog(base, ui, storage_dialog)) modal = storage_dialog;
    float x = 0, width = 0, height = 0;
    std::memcpy(&height, &ctx.ebx, sizeof(height));
    if (!Field(base, ctx.esp, 0x14, x) || !Field(base, ctx.esp, 0x18, width) ||
        !std::isfinite(x) || !std::isfinite(width) || !std::isfinite(height) ||
        x < 0 || width <= 0 || width > 1 || x + width > 1.001f || height <= 0 || height > .15f) return false;
    // Capture presentation before this update changes the input route; keep native controller icons.
    return pc::ReplaceMenuPrompt(ui, page, modal, slot, count, code, x, .85f, width, height);
}

static void DialogPointer(X86Context& ctx, uint8_t* base, bool storage) {
    // 1BFF68: original update has selected the active confirmation at UI+4FC.
    uint32_t page = 0, dialog = 0, begin = 0, end = 0, previous = 0;
    const uint32_t ui = ctx.ebp;
    uint8_t active = 0;
    if (!Owner(base, ui, page, false, storage) || !Field(base, ui, storage ? 0x53c : 0x4fc, dialog) || dialog != ctx.ecx ||
        !Vtable(base, dialog, 0x28f988) || !Field(base, dialog, 4, active) || !active ||
        !Field(base, dialog, 0x2c, begin) || !Field(base, dialog, 0x30, end) ||
        !begin || end < begin || (end - begin) % 4 || end - begin > 32 * 4 ||
        !Field(base, dialog, 0x28, previous)) return;
    pc::MenuPointer event;
    if (!pc::ConsumeMenuPointer(ui, page, dialog, event) || ctx.eax != UINT32_MAX) return;
    if (event.back) { ctx.eax = 7; return; }
    float x = 0, y = 0;
    if (!Viewport(base) || !Point(event, x, y)) return;
    // Nonselectable prompt/wrapped text may share the vector. Ordinals count
    // only choice+C, exactly as native 1CDEF0/1CDF20 do.
    uint32_t ordinal = 0, hovered = UINT32_MAX;
    for (uint32_t address = begin; address < end; address += 4) {
        uint32_t choice = 0, widget = 0; uint8_t selectable = 0;
        if (!Read(base, address, choice) || !Field(base, choice, 0xc, selectable)) return;
        if (!selectable) continue;
        Rect rect{};
        if (!Read(base, choice, widget) || !Bounds(base, widget, 0x28f940, rect)) return;
        if (rect.Contains(x, y)) hovered = ordinal;
        ++ordinal;
    }
    if (!ordinal || (previous != UINT32_MAX && previous >= ordinal) || hovered == UINT32_MAX) return;
    if (hovered != previous && !SelectDialog(ctx, base, dialog, hovered)) return;
    if (event.select) ctx.eax = 6; // Original dialog returns the selected result and owns every consequence.
}

void MinorityDialogPointer(X86Context& ctx, uint8_t* base) { DialogPointer(ctx, base, false); }
void MinorityStorageDialogPointer(X86Context& ctx, uint8_t* base) {
    // 1BFD55 pushes EDX into the same native choice handler as the ordinary dialog.
    auto call = ctx; call.eax = ctx.edx;
    DialogPointer(call, base, true);
    ctx.edx = call.eax;
}

void MinorityPanelPointer(X86Context& ctx, uint8_t* base) {
    // 1BF403 follows LEA EAX,[EDX-2]; the original storage hook already ran.
    const uint32_t ui = ctx.esi;
    uint32_t page = 0, panel = 0, state = 0, id = 0, count = 0, previous = 0;
    if (!Owner(base, ui, page) || !Inactive(base, ui, 0x4fc) ||
        !Field(base, ui, 0x56c, state) || state != 4 ||
        !Field(base, ui, 0xabc, panel) || !Vtable(base, panel, 0x28f720) ||
        !Field(base, panel, 8, id) || !Field(base, ui, 0xac0, count) || count > 128 ||
        !Field(base, ui, 0xac4, previous)) return;
    const bool naming = id == 0x26;
    const bool cheat_entry = id == 0x23;
    const bool keyboard = naming || cheat_entry;
    uint32_t page_id = 0;
    const bool results = id >= 0x40 && id <= 0x43 && Field(base, page, 8, page_id) && page_id == 0x3f;
    if ((keyboard || (results && !count)) ? (count != 0 || previous != 0) : (!count || previous >= count)) return;
    if (cheat_entry) {
        uint32_t parent = 0, type = 0, begin = 0, end = 0, key = 0;
        std::array<char, 14> code{};
        if (!Field(base, page, 8, parent) || parent != 0x21 ||
            !Field(base, panel, 0x18, type) || type != 0 ||
            !Field(base, panel, 0x2c, begin) || !Field(base, panel, 0x30, end) || begin != end ||
            !Field(base, ui, 0x764, key) || key >= 39 ||
            !Field(base, ui, 0x768, code) || !std::memchr(code.data(), 0, code.size())) return;
    }
    pc::MenuPointer event;
    if (!pc::ConsumeMenuPointer(ui, page, panel, event) || ctx.edx != UINT32_MAX) return;
    const bool slots = id == 0x2a || id == 0x2c;
    if (slots || naming) {
        uint32_t parent = 0, storage = 0, operation = 0, device = 0, begin = 0, end = 0;
        if (!Field(base, page, 8, parent) || parent != (naming ? 0x25u : id == 0x2a ? 0x29u : 0x2bu) ||
            !Field(base, panel, 0x2c, begin) || !Field(base, panel, 0x30, end) ||
            (naming ? (begin != end) : (count != 8 || !begin || begin > UINT32_MAX - 32 || end != begin + 32)) ||
            !Read(base, 0x2ef6e0, storage) || !Field(base, storage, 0x4150, operation) || operation != UINT32_MAX ||
            !Field(base, storage, 0x4140, device) || device != 0) return;
        if (naming) {
            uint32_t type = 0, selected_key = 0, slot = 0;
            std::array<char, 14> name{};
            if (!Field(base, panel, 0x18, type) || type != 0 ||
                !Field(base, ui, 0x764, selected_key) || selected_key >= 39 ||
                !Field(base, storage, 0x4118, slot) || slot >= 8 ||
                !Field(base, ui, 0x768, name) || !std::memchr(name.data(), 0, name.size())) return;
        }
    }
    auto action = [&](uint32_t value) { ctx.edx = value; ctx.eax = value - 2; };
    if (event.back) { action(7); return; }
    float x = 0, y = 0;
    if (!Viewport(base) || !Point(event, x, y)) return;
    if (event.select) {
        const auto footer = FooterAction(base, ui, x, y, results);
        if (footer != UINT32_MAX) { action(footer); return; }
    }
    if (keyboard) {
        // Native keys 0..36, Delete 37 and Done 38 are contiguous text widgets.
        // Save naming and cheat entry share native 1BCA60; it owns editing and submission.
        std::array<Rect, 39> keys{};
        for (uint32_t i = 0; i < keys.size(); ++i) {
            uint32_t widget = 0;
            if (!Field(base, ui, 0x6c8 + i * 4, widget) || !Bounds(base, widget, 0x28f940, keys[i])) return;
        }
        for (uint32_t i = 0; i < keys.size(); ++i) {
            if (!keys[i].Contains(x, y)) continue;
            std::memcpy(base + ui + 0x764, &i, 4);
            if (event.select) action(6);
            return;
        }
        return;
    }
    if (id == 0x1a) {
        uint32_t orientation = 0;
        if (count != 4 || !Field(base, panel, 0x1c, orientation) || orientation != 1) return;
        for (unsigned i = 0; i < 2; ++i) {
            uint32_t widget = 0; Rect rect{};
            if (event.select && Field(base, ui, 0x4b8 + i * 4, widget) &&
                Bounds(base, widget, 0x28f8c8, rect) && rect.Contains(x, y)) {
                action(i ? 10 : 8); return;
            }
        }
        return;
    }
    const bool market = id >= 0x34 && id <= 0x37;
    const bool special = id >= 0x1c && id <= 0x20;
    if (special || slots || market) {
        uint32_t type = 0, orientation = 0, parent = 0;
        if (!Field(base, panel, 0x18, type) || type != (market ? 5u : id == 0x1e ? 6u : 4u) ||
            !Field(base, panel, 0x1c, orientation) || orientation != 1 ||
            (special && (!Field(base, page, 8, parent) || parent != 0x1b)) ||
            (market && (!Field(base, page, 8, parent) || parent != 0x33))) return;
        // Native 8/10 retain carousel wrap, sound and preview.
        for (unsigned i = 0; count > 1 && i < 2; ++i) {
            uint32_t widget = 0; Rect rect{};
            if (Field(base, ui, 0x4b8 + i * 4, widget) && Bounds(base, widget, 0x28f8c8, rect) &&
                rect.Contains(x, y) && event.select) { action(i ? 10 : 8); return; }
        }
        uint32_t widget = 0; Rect rect{};
        // Shop previews are previous/current/next. Only current requests native Buy confirmation.
        if (market && event.select) {
            for (unsigned i = 0; i < 3; ++i) {
                if (i != 1 && count <= 1) continue;
                if (Field(base, ui, 0x108 + i * 4, widget) && Bounds(base, widget, 0x28f8c8, rect) &&
                    rect.Contains(x, y)) { action(i == 0 ? 8 : i == 1 ? 6 : 10); return; }
            }
        }
        // Native Heroes uses UI+114; the other Special previews use UI+104 (1B0710).
        if (special && event.select && Field(base, ui, id == 0x1f ? 0x114 : 0x104, widget) && Bounds(base, widget, 0x28f8c8, rect) &&
            rect.Contains(x, y)) { action(6); return; }
        if (event.select && Field(base, ui, 0x57c, widget) && Bounds(base, widget, 0x28f940, rect) &&
            rect.Contains(x, y)) action(6);
        return;
    }
    if ((id != 0x19 && id != 0x3c) || count != 4) return;
    uint32_t begin = 0, end = 0, scroll = 0;
    if (!Field(base, panel, 0x2c, begin) || !Field(base, panel, 0x30, end) || !begin || end < begin || end - begin != 16 ||
        !Field(base, ui, 0xac8, scroll) || scroll != 0) return;
    std::array<Rect, 4> labels{}; std::array<Rect, 3> bars{}, knobs{};
    for (uint32_t i = 0; i < 4; ++i) {
        uint32_t row = 0, type = 0, widget = 0;
        if (!Read(base, begin + i * 4, row) || !Field(base, row, 0x14, type) || type != i + 5 ||
            !Field(base, ui, 0x57c + i * 4, widget) || !Bounds(base, widget, 0x28f940, labels[i])) return;
        if (i < 3 && (!Field(base, ui, 0x4e4 + i * 4, widget) || !Bounds(base, widget, 0x28f8c8, bars[i]) ||
            !Field(base, ui, 0x4f0 + i * 4, widget) || !Bounds(base, widget, 0x28f8c8, knobs[i]))) return;
    }
    for (uint32_t i = 0; i < 4; ++i) {
        const bool slider = i < 3 && bars[i].Contains(x, y);
        if (!slider && !labels[i].Contains(x, y)) continue;
        std::memcpy(base + ui + 0xac4, &i, 4);
        // A click to either side of the original knob performs one native
        // adjustment. Nothing writes the profile or bypasses Apply/Cancel.
        if (event.select && slider) {
            if (x < knobs[i].x) action(8);
            else if (x > knobs[i].x + knobs[i].w) action(10);
        } else if (event.select && i == 3) action(8); // Original subtitles toggle.
        return;
    }
}
