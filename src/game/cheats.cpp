#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <array>
#include <atomic>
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
bool Roster(uint8_t* base, uint32_t descriptor) {
    uint32_t vtable = 0, id = 0, type = 0, layout = 0;
    return Read(base, descriptor, vtable) && vtable == 0x28f720 &&
           Field(base, descriptor, 8, id) && id == 0x1f &&
           Field(base, descriptor, 0x18, type) && type == 4 &&
           Field(base, descriptor, 0x1c, layout) && layout == 1;
}
bool Children(uint8_t* base, uint32_t page, uint32_t& begin, uint32_t& count) {
    uint32_t end = 0;
    if (!Field(base, page, 0x2c, begin) || !Field(base, page, 0x30, end) ||
        !begin || end < begin || (end - begin) % 4 || end - begin > 128 * 4) return false;
    count = (end - begin) / 4;
    return true;
}
bool Child(uint8_t* base, uint32_t page, uint32_t id, uint32_t& child) {
    uint32_t begin = 0, count = 0;
    if (!Children(base, page, begin, count)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t item = 0, actual = 0;
        if (!Read(base, begin + i * 4, item) || !Field(base, item, 8, actual)) return false;
        if (actual == id) { child = item; return true; }
    }
    return false;
}
bool Frontend(uint8_t* base, uint32_t ui) {
    uint32_t frontend = 0, current = 0, kind = 0;
    uint8_t enabled = 0;
    return Read(base, 0x2ef7b4, frontend) && Read(base, frontend, current) && current == ui &&
           Field(base, ui, 0x7c, kind) && kind == 0 &&
           Field(base, ui, 0x574, enabled) && enabled;
}
// The original builder runs all ten eligibility tests in one call. Snapshot once
// so a UI-thread setting change cannot produce a partly expanded roster.
thread_local bool unlock_roster = false;
constexpr std::array<uint32_t, 11> row_ids{UINT32_MAX, 7, 9, 8, 10, 11, 12, 13, 14, 15, 16};
constexpr std::array<const char*, 10> hero_names{
    "hero_ookie", "hero_nikki", "hero_moseley", "hero_clown", "hero_superjohn",
    "hero_gijohn", "hero_convict", "hero_robot", "hero_zombie", "hero_lizard"};
}  // namespace

void MinorityHeroesBegin(X86Context&, uint8_t*) {
    unlock_roster = pc::AlternateHeroesUnlocked();
}

void MinorityHeroesEligible(X86Context& ctx, uint8_t* base) {
    if (!unlock_roster) return;
    uint32_t profile = 0;
    if (!Read(base, 0x2dbd0c, profile) || !profile || profile != ctx.eax || !Roster(base, ctx.esi)) return;
    // Change only the original predicate operand, never profile bytes or bits.
    ctx.ecx = (ctx.ecx & 0xffffff00u) | 1u;
}

void MinorityHeroesRefresh(X86Context& ctx, uint8_t* base) {
    uint32_t parent = 0, id = 0, selected = 0, begin = 0, count = 0, item = 0, tree = 0;
    if (!Frontend(base, ctx.esi) || !Field(base, ctx.esi, 0x548, parent) || parent != ctx.eax ||
        !Field(base, parent, 8, id) || id != 0x1b || !Roster(base, ctx.edi) ||
        !Field(base, ctx.esi, 0x54c, selected) || !Children(base, parent, begin, count) || selected >= count ||
        !Read(base, begin + selected * 4, item) || item != ctx.edi ||
        !Field(base, ctx.esi, 0x568, tree) || !Field(base, tree, 8, id) || id != 0) return;
    // Follow the exact original root -> title -> main -> Special -> Heroes tree.
    for (uint32_t child_id : {1u, 2u, 0x1bu, 0x1fu}) {
        if (!Child(base, tree, child_id, tree)) return;
    }
    uint32_t stack_word = 0;
    if (tree != ctx.edi || ctx.esp < 4 || !Read(base, ctx.esp - 4, stack_word)) return;
    X86Context call;
    std::memcpy(&call, &ctx, sizeof(call));
    call.ecx = ctx.esi;
    call.esp -= 4;
    constexpr uint32_t return_marker = 0xfffffff0u; // Same host-call sentinel as kernel::CallGuest.
    std::memcpy(base + call.esp, &return_marker, sizeof(return_marker));
    x86_icall(call, base, 0x1b6f90); // Original clear/rebuild owns row allocation and strings.
    std::memcpy(base + ctx.esp - 4, &stack_word, sizeof(stack_word));
    // Both on and off rebuild here, before the native count/locked-menu test.
    static std::atomic<unsigned> reports{0};
    if (diag::Enabled && reports.load(std::memory_order_relaxed) < 8 && reports.fetch_add(1, std::memory_order_relaxed) < 8)
        LOGR("CHEATS alternate_heroes=%s native_roster_refreshed ui=%08X", unlock_roster ? "all" : "original", ctx.esi);
}

void MinorityHeroesHighlight(X86Context& ctx, uint8_t* base) {
    if (!unlock_roster) return;
    uint32_t descriptor = 0, count = 0, begin = 0, native_count = 0, current = 0, previous = 0;
    if (!Frontend(base, ctx.esi) || !Field(base, ctx.esi, 0xabc, descriptor) || !Roster(base, descriptor) ||
        !Field(base, ctx.esi, 0xac0, native_count) || native_count != row_ids.size() ||
        !Children(base, descriptor, begin, count) || count != row_ids.size() ||
        !Field(base, ctx.esi, 0xac4, previous) || !Read(base, 0x2ddb6c, current) || !current) return;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t row = 0, id = 0;
        if (!Read(base, begin + i * 4, row) || !Field(base, row, 0x14, id) || id != row_ids[i]) return;
    }
    std::array<char, 32> name{};
    if (!Read(base, current, name) || !std::memchr(name.data(), 0, name.size())) return;
    for (uint32_t i = 0; i < hero_names.size(); ++i) {
        if (std::strcmp(name.data(), hero_names[i]) == 0) {
            const uint32_t index = i + 1;
            std::memcpy(base + ctx.esi + 0xac4, &index, sizeof(index));
            return;
        }
    }
}
