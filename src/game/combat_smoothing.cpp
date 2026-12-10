#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

bool MinorityShoulderGameplayOwner(uint8_t* base, uint32_t hero);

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
bool OrdinaryClip(uint8_t* base, uint32_t name, char (&text)[16]) {
    // Original PAS names: JB_MELEE_Q, QQ, QQS, S... Paired G/x, running attacks,
    // weapons, reactions and all other families retain their original sampling.
    if (!Field(base, name, 4, text) || std::memcmp(text, "JB_MELEE_", 9)) return false;
    unsigned n = 9;
    while (n < 12 && (text[n] == 'Q' || text[n] == 'S')) ++n;
    return n > 9 && text[n] == '\0';
}
bool Descendant(uint8_t* base, uint32_t entity, uint32_t hero) {
    int16_t index = -1;
    if (entity == hero || !Field(base, entity, 0x108, index) || index < 0) return false;
    for (unsigned depth = 0; depth < 32; ++depth) {
        uint32_t link = 0, parent = 0;
        if (!Field(base, entity, 0xc, link) || !Field(base, link, 8, parent) || !parent || parent == entity) return false;
        if (parent == hero) return true;
        entity = parent;
    }
    return false;
}
void Trace(uint8_t* base, uint32_t hero, uint32_t tree, const char* clip) {
    static const bool enabled = [] { const char* v = diag::Environment("MR_CAMERA_TRACE"); return v && !std::strcmp(v, "1"); }();
    static thread_local unsigned rows = 0, samples = 0;
    static thread_local uint32_t last = 0;
    uint32_t now = 0;
    if (!enabled) return;
    ++samples;
    if (rows >= 120 || !Read(base, 0x2f0360, now) || (rows && uint32_t(now - last) < 500)) return;
    LOGR("CAMERA event=shoulder_combat_interpolation hero=%08X tree=%08X clip=%s samples=%u interval_limit_ms=17 clock_unchanged=1", hero, tree, clip, samples);
    last = now; samples = 0; ++rows;
}
}

// Original132320 rounds dense quaternion keys to an endpoint. At1324D7 its
// interval<=17ms, game scale==1 and playback rate==1 checks have already passed;
// 13254C is the original fractional quaternion interpolation path. This hook
// only chooses that path. It writes no guest data, registers, flags or clocks.
bool MinorityShoulderCombatInterpolate(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled() || ctx.ebx < 0x50) return false;
    uint32_t caller = 0, track = 0, world = 0, hero = 0, slots = 0, tree = 0, owner = 0;
    uint32_t handle = 0, manager = 0, registered = 0, generation = 0, body = 0, state = 0;
    uint32_t index = 0, vtable = 0, row = 0, flags = 0, secondary = 0, clip = 0, first = 0, end = 0;
    uint16_t track_flags = 0, tree_flags = 0;
    // Both native pose evaluators keep their track in ESI across this call.
    // The saved caller ESI and return address are at sampler SP+4 and SP+3C.
    if (!Field(base, ctx.esp, 0x3c, caller) || (caller != 0x133182 && caller != 0x1332d6) ||
        !Field(base, ctx.esp, 4, track) || !Read(base, track, vtable) || vtable != 0x28d40c ||
        !Field(base, track, 4, track_flags) || (track_flags & 0x81) || !(track_flags & 0x1000) ||
        !Read(base, 0x2dafe8, world) || !Field(base, world, 0x110, hero) ||
        !MinorityShoulderGameplayOwner(base, hero) ||
        !Field(base, hero, 0x134, handle) || !Read(base, 0x2db9f8, manager) ||
        !Field(base, manager, 0xa0 + ((handle >> 3) & 0x3ff) * 8, registered) || registered != hero ||
        !Field(base, manager, 0xa4 + ((handle >> 3) & 0x3ff) * 8, generation) || generation != (handle >> 13) ||
        !Field(base, hero, 0xa0, slots) || !Read(base, slots, tree) || tree != ctx.ebx - 0x50 ||
        !Field(base, tree, 8, owner) || owner != hero || !Field(base, tree, 4, tree_flags) || (tree_flags & 0x1010) != 0x1010 ||
        !Field(base, tree, 0x84, secondary) || secondary ||
        !Field(base, hero, 0x130, body) || !Field(base, body, 0x30, index) || index != 0x15 ||
        !Field(base, body, 0x88, state) || !Read(base, state, vtable) || vtable != 0x28cdfc ||
        !Field(base, body, 0xf8, row) || !row || !Field(base, row, 0xc, flags) || (flags & 8) ||
        !Field(base, tree, 0x44, clip)) return false;
    char name[16]{};
    if (!OrdinaryClip(base, clip, name) || !Field(base, tree, 0x74, first) || !Field(base, tree, 0x78, end) ||
        first >= end || (end - first) % 4 || (end - first) / 4 > 96) return false;
    pc::ShoulderLook input{};
    if (!pc::ShoulderLookSnapshot(input)) return false;
    for (uint32_t at = first; at < end; at += 4) {
        uint32_t node = 0, actual = 0, entity = 0;
        if (!Read(base, at, node) || !Field(base, node, 0xc, actual)) return false;
        if (actual != track) continue;
        if (!Field(base, node, 8, entity) || !Descendant(base, entity, hero)) return false;
        Trace(base, hero, tree, name);
        return true;
    }
    return false;
}
