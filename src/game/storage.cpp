#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <atomic>
#include <array>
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
struct Panel { uint32_t parent, child, descriptor, storage; };
bool Ready(uint8_t* base, uint32_t ui, Panel& panel, uint32_t expected_state = 4,
           uint32_t expected_operation = UINT32_MAX) {
    uint32_t kind = 0, state = 0, page = 0, operation = 0;
    uint8_t enabled = 0;
    if (pc::SettingsOpen() || !Field(base, ui, 0x7c, kind) || (kind != 0 && kind != 2) ||
        !Field(base, ui, 0x56c, state) || state != expected_state ||
        !Field(base, ui, 0x574, enabled) || !enabled ||
        !Field(base, ui, 0x548, page) || !Field(base, page, 8, panel.parent) ||
        !Field(base, ui, 0xabc, panel.descriptor) || !Field(base, panel.descriptor, 8, panel.child) ||
        !Read(base, 0x2ef6e0, panel.storage) ||
        !Field(base, panel.storage, 0x4150, operation) || operation != expected_operation) return false;
    // 414C remains set after Cancel. Actual dialog visibility below owns input.
    // Original update consumes dialog input before reaching the panel dispatcher.
    for (uint32_t offset : {0x4fcu, 0x53cu, 0xaf4u}) {
        uint32_t dialog = 0;
        if (!Field(base, ui, offset, dialog) || !Field(base, dialog, 4, enabled) || enabled) return false;
    }
    return true;
}
void Report(const char* action, uint32_t ui, uint32_t page) {
#ifndef XBE_QUIET_RELEASE
    static std::atomic<unsigned> rows{0};
    if (rows.load(std::memory_order_relaxed) < 8 && rows.fetch_add(1, std::memory_order_relaxed) < 8)
        LOGR("STORAGE pc_device=%s ui=%08X page=%02X backend=existing_local_hdd", action, ui, page);
#endif
}
bool SoleDevice(uint8_t* base, uint32_t ui, const Panel& panel) {
    uint32_t count = 0, selected = 0, begin = 0, end = 0, row = 0;
    uint8_t available = 0, row_available = 0;
    return Field(base, ui, 0xac0, count) && count == 1 &&
        Field(base, ui, 0xac4, selected) && selected == 0 &&
        Field(base, panel.descriptor, 0x2c, begin) && Field(base, panel.descriptor, 0x30, end) &&
        begin <= UINT32_MAX - 4 && end == begin + 4 && Read(base, begin, row) &&
        Field(base, row, 0x18, row_available) && row_available &&
        Field(base, panel.storage, 0x411c, available) && available;
}
bool EmptyLoad(uint8_t* base, const Panel& panel) {
    uint32_t result = 0; uint8_t saving = 0, occupied = 0;
    // Original 1C7EFA/1C6B80: successful enumeration, load mode, eight empty slots.
    if (!Field(base, panel.storage, 0x4128, result) || (result != 0 && result != 0xffffffec) ||
        !Field(base, panel.storage, 0x414d, saving) || saving) return false;
    for (uint32_t i = 0; i < 8; ++i)
        if (!Field(base, panel.storage, 0x20 + i * 0x81c, occupied) || occupied) return false;
    return true;
}
bool ShowEmptyLoad(X86Context& original, uint8_t* base) {
    std::array<uint8_t, 256> saved{};
    if (original.esp < saved.size() || !Read(base, original.esp - saved.size(), saved)) return false;
    const uint32_t scratch = original.esp - saved.size();
    auto call = original;
    auto invoke = [&](uint32_t target, uint32_t receiver, std::initializer_list<uint32_t> args) {
        call.ecx = receiver; call.esp = scratch + 128;
        for (auto arg = args.end(); arg != args.begin();) {
            call.esp -= 4; const uint32_t value = *--arg;
            std::memcpy(base + call.esp, &value, 4);
        }
        call.esp -= 4; const uint32_t marker = 0xfffffff0;
        std::memcpy(base + call.esp, &marker, 4);
        x86_icall(call, base, target);
    };
    // Native Back restores the main menu; native one-choice dialog owns dismissal.
    invoke(0x1bce70, original.ebp, {7});
    const char message[] = "No saved games found.";
    const char button[] = "Back";
    std::memcpy(base + scratch + 192, message, sizeof(message));
    std::memcpy(base + scratch + 224, button, sizeof(button));
    invoke(0xb0be0, scratch + 160, {scratch + 192});
    invoke(0xb0be0, scratch + 164, {scratch + 224});
    uint32_t text = 0, label = 0;
    std::memcpy(&text, base + scratch + 160, 4);
    std::memcpy(&label, base + scratch + 164, 4);
    invoke(0x1b1380, original.ebp, {text, label, 0, 0}); // Consumes both native strings.
    std::memcpy(base + scratch, saved.data(), saved.size());
    // The click that opened Load Game must not also dismiss its new dialog.
    const uint32_t idle = UINT32_MAX;
    std::memcpy(base + original.esp + 0x3c, &idle, 4);
    return true;
}
}  // namespace

void MinorityStorageSelect(X86Context& ctx, uint8_t* base) {
    if (ctx.edx != UINT32_MAX) return; // Preserve an actual button, including Back.
    Panel panel{};
    if (!Ready(base, ctx.esi, panel) ||
        !((panel.parent == 0x27 && panel.child == 0x28) || (panel.parent == 0xd && panel.child == 0xe)) ||
        !SoleDevice(base, ctx.esi, panel)) return;
    // Native action6 chooses the sole original device, then runs its own checks.
    ctx.edx = 6;
    Report("select", ctx.esi, panel.child);
}

bool MinorityStorageLoadReady(X86Context& ctx, uint8_t* base) {
    // 1C010C: discovery completed and built the load-device descriptor, before its first draw.
    Panel panel{}; uint32_t input = 0;
    std::array<uint32_t, 2> saved{};
    if (!Ready(base, ctx.ebp, panel, 3) || panel.parent != 0xd || panel.child != 0xe ||
        !SoleDevice(base, ctx.ebp, panel) || !Field(base, ctx.esp, 0x3c, input) ||
        (input != UINT32_MAX && input != 6) || ctx.esp < 8 || !Read(base, ctx.esp - 8, saved)) return false;
    if (EmptyLoad(base, panel) && ShowEmptyLoad(ctx, base)) return false;
    auto call = ctx;
    call.ecx = ctx.ebp; call.esp -= 8;
    const std::array<uint32_t, 2> args{0xfffffff0u, 6u};
    std::memcpy(base + call.esp, args.data(), sizeof(args));
    x86_icall(call, base, 0x1bce70); // Native device selection retains checking and error handling.
    std::memcpy(base + ctx.esp - 8, saved.data(), sizeof(saved));
    uint32_t operation = 0;
    if (call.eax != 1 || !Field(base, panel.storage, 0x4150, operation) || operation != 7) return false;
    ctx.esi = panel.storage;
    Report("load_before_draw", ctx.ebp, panel.child);
    return true; // Continue the existing storage-result loop in this same update.
}

bool MinorityStorageSlotsReady(X86Context& ctx, uint8_t* base) {
    // Cached device enumeration advances to phase 2 but returns Pending (2).
    // Consume that ready phase before drawing; never spin on phase 1 I/O or dialogs.
    Panel panel{}; uint32_t phase = 0;
    if (ctx.eax != 2 || !Ready(base, ctx.ebp, panel, 3, 7) ||
        panel.parent != 0xd || panel.child != 0xe || ctx.esi != panel.storage ||
        !SoleDevice(base, ctx.ebp, panel) ||
        !Field(base, panel.storage, 0x4154, phase) || phase != 2) return false;
    Report("slots_ready_before_draw", ctx.ebp, panel.child);
    return true;
}

void MinorityStorageBack(X86Context& ctx, uint8_t* base) {
    if (ctx.edi != 0x2a && ctx.edi != 0x2c) return;
    Panel panel{};
    uint32_t selected_device = 0;
    if (!Ready(base, ctx.esi, panel) || panel.child != ctx.edi ||
        !Field(base, panel.storage, 0x4140, selected_device) || selected_device != 0) return;
    if (panel.parent == 0x29 && panel.child == 0x2a) ctx.edi = 0x28;
    else if (panel.parent == 0x2b && panel.child == 0x2c) ctx.edi = 0xe;
    else return;
    // Run the original device-cancel case, retaining save-abandon confirmations.
    Report("back", ctx.esi, panel.child);
}
