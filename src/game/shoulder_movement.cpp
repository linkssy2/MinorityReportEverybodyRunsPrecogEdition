#include "../common/pc_controls.h"
#include "shoulder_pose.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "core/log.h"
#include "kernel/memory.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

bool MinorityShoulderHeading(uint8_t* base, uint32_t hero, float& x, float& z);
bool MinorityShoulderPendingHeading(uint8_t* base, uint32_t hero, float& x, float& z);
bool MinorityShoulderLockHeading(uint8_t* base, uint32_t hero, float& x, float& z);

namespace {
struct MoveVector { float x, y, z; };
template<class T> bool ReadMove(uint8_t* base, uint32_t address, T& value) {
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
template<class T> bool MoveField(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && ReadMove(base, object + offset, value);
}
bool MovementOwner(uint8_t* base, uint32_t hero, uint32_t state, uint32_t body, MoveVector& heading) {
    uint32_t actual_body = 0, index = 0, active = 0, vtable = 0, action = 0, flags = 0;
    uint32_t link = 0, parent = 0, matrix = 0, controller = 0;
    uint32_t world = 0, local_hero = 0;
    return ReadMove(base, 0x2dafe8, world) && MoveField(base, world, 0x110, local_hero) && local_hero == hero &&
        MoveField(base, hero, 0x130, actual_body) && actual_body == body &&
        MoveField(base, body, 0x30, index) && index < 32 &&
        MoveField(base, body, 0x34 + index * 4, active) && active == state &&
        ReadMove(base, state, vtable) && vtable == 0x28cc8c &&
        MoveField(base, body, 0xf8, action) &&
        (!action || (MoveField(base, action, 0xc, flags) && !(flags & 8))) &&
        MoveField(base, hero, 0xc, link) &&
        (!link || (MoveField(base, link, 8, parent) && !parent)) &&
        MoveField(base, hero, 0x54, matrix) && matrix == hero + 0x14 &&
        MoveField(base, hero, 0x13c, controller) && MoveField(base, controller, 4, flags) &&
        MinorityShoulderHeading(base, hero, heading.x, heading.z) &&
        std::isfinite(heading.x) && std::isfinite(heading.z) &&
        std::abs(heading.x * heading.x + heading.z * heading.z - 1.0f) < .001f;
}
bool MovementState(uint8_t* base, uint32_t hero, uint32_t& state, uint32_t& body, MoveVector& heading) {
    uint32_t index = 0;
    return MoveField(base, hero, 0x130, body) && MoveField(base, body, 0x30, index) && index < 32 &&
        MoveField(base, body, 0x34 + index * 4, state) && MovementOwner(base, hero, state, body, heading);
}
bool CarryHandle(uint8_t* base, uint32_t handle, uint32_t& entity) {
    uint32_t registry = 0, generation = 0, current = 0;
    const uint32_t slot = ((handle >> 3) & 0x3ff) * 8;
    return handle && ReadMove(base, 0x2db9f8, registry) &&
        MoveField(base, registry, 0xa0 + slot, entity) &&
        MoveField(base, registry, 0xa4 + slot, generation) && generation == (handle >> 13) &&
        MoveField(base, entity, 0x134, current) && current == handle;
}
bool CarryUnparented(uint8_t* base, uint32_t entity) {
    uint32_t link = 0, parent = 0;
    return MoveField(base, entity, 0xc, link) && (!link || (MoveField(base, link, 8, parent) && !parent));
}
bool CarryMotion(uint8_t* base, uint32_t hero, uint32_t& body, uint32_t& state,
                 uint32_t& tree, uint32_t& node, MoveVector& heading, MoveVector& travel) {
    uint32_t world = 0, current = 0, handle = 0, target_handle = 0, target = 0, target_body = 0, target_state = 0;
    uint32_t flags = 0, slots = 0, first = 0, end = 0, name = 0, clip = 0, secondary = 0;
    uint16_t tree_flags = 0; int16_t root_index = 0; float duration = 0;
    // Original11EFA0 stage3 and120130 describe the reciprocal stable carry pair.
    // No health test: native carry deliberately supports both live and dead NPCs.
    if (!ReadMove(base, 0x2dafe8, world) || !MoveField(base, world, 0x110, current) || current != hero ||
        !MoveField(base, hero, 0x134, handle) || !CarryHandle(base, handle, current) || current != hero ||
        !MoveField(base, hero, 0x130, body) || !MoveField(base, body, 0x30, current) || current != 0x12 ||
        !MoveField(base, body, 0x7c, state) || !ReadMove(base, state, current) || current != 0x28cfb8 ||
        !MoveField(base, state, 4, current) || current != 0x12 ||
        !MoveField(base, state, 8, current) || current != 3 ||
        !MoveField(base, state, 0x34, current) || current ||
        !MoveField(base, state, 0x6c, flags) || !(flags & 2) ||
        !MoveField(base, state, 0xc, target_handle) || !CarryHandle(base, target_handle, target) || target == hero ||
        !MoveField(base, target, 0x130, target_body) || !MoveField(base, target_body, 0x30, current) || current != 0x13 ||
        !MoveField(base, target_body, 0x80, target_state) || !ReadMove(base, target_state, current) || current != 0x28d018 ||
        !MoveField(base, target_state, 4, current) || current != 0x13 ||
        !MoveField(base, target_state, 0xc, current) || current != 1 ||
        !MoveField(base, target_state, 0x10, current) || current != handle ||
        !CarryUnparented(base, hero) ||
        !MoveField(base, hero, 0x54, current) || current != hero + 0x14 ||
        !MoveField(base, hero, 0x10, flags) || !(flags & 1) ||
        !MoveField(base, hero, 0x108, root_index) || root_index >= 0 ||
        !MoveField(base, hero, 0xa0, slots) || !ReadMove(base, slots, tree) ||
        !MoveField(base, tree, 8, current) || current != hero ||
        !MoveField(base, tree, 4, tree_flags) || (tree_flags & 0x1010) != 0x1010 ||
        !MoveField(base, tree, 0x48, clip) || !clip || !MoveField(base, tree, 0x44, name) ||
        !MoveField(base, tree, 0x58, duration) || duration != 1.f ||
        !MoveField(base, tree, 0x84, secondary) || (secondary && secondary != clip) ||
        !MoveField(base, tree, 0x74, first) || !MoveField(base, tree, 0x78, end) || first >= end ||
        !ReadMove(base, first, node) || !MoveField(base, node, 8, current) || current != hero) return false;
    // All13 retail hero packages with this carry row have the same identity-root
    // clip. Direct11ED46 playback does not publish the locomotion PAS row at F8.
    constexpr char expected[] = "JB_grab_move_forward";
    char actual[sizeof(expected)]{};
    if (!MoveField(base, name, 4, actual) || std::memcmp(actual, expected, sizeof(expected)) ||
        !MoveField(base, state, 0x20, travel)) return false;
    const float length = std::hypot(travel.x, travel.z);
    pc::ShoulderLook input{};
    if (!std::isfinite(length) || length < .001f || !std::isfinite(travel.y) ||
        !pc::ShoulderLookSnapshot(input) ||
        !MinorityShoulderHeading(base, hero, heading.x, heading.z) ||
        !std::isfinite(heading.x) || !std::isfinite(heading.z) ||
        std::abs(heading.x * heading.x + heading.z * heading.z - 1.f) >= .001f) return false;
    travel = {travel.x / length, 0, travel.z / length};
    return true;
}
struct JumpLaunch {
    uint8_t* base = nullptr;
    uint32_t hero = 0, world = 0, handle = 0, body = 0, state = 0, command = 0, stack = 0;
    MoveVector forward{};
};
thread_local JumpLaunch jump_launch;
constexpr const char* jump_clips[] = {
    "JB_JUMP_DIRECTIONAL_COMPRESS", "JB_JUMP_DIRECTIONAL_SPRING",
    "JB_JUMP_DIRECTIONAL_LAND_2_CALM", "JB_JUMP_DIRECTIONAL_LAND_2_RUN",
    "JB_JUMP_STATIONARY_COMPRESS", "JB_JUMP_STATIONARY_SPRING", "JB_JUMP_STATIONARY_LAND",
    "JB_JUMP_STATIONARY_ARMED_COMPRESS", "JB_JUMP_STATIONARY_ARMED_SPRING", "JB_JUMP_STATIONARY_ARMED_LAND"
};
int JumpClipName(uint8_t* base, uint32_t name) {
    char text[48]{};
    for (uint32_t i = 0; i < sizeof(text); ++i) {
        if (!MoveField(base, name, 4 + i, text[i])) return -1;
        if (!text[i]) {
            for (unsigned j = 0; j < std::size(jump_clips); ++j) if (!std::strcmp(text, jump_clips[j])) return int(j);
            return -1;
        }
    }
    return -1;
}
bool JumpFamily(uint8_t* base, uint32_t body) {
    uint32_t database = 0, count = 0, groups = 0, names = 0;
    if (!MoveField(base, body, 0xf4, database) || !MoveField(base, database, 0x10, count) || count > 64 ||
        !MoveField(base, database, 0x14, groups) || groups > UINT32_MAX - count * 0x1c ||
        !MoveField(base, database, 0xc, names)) return false;
    // Original104EA0 walks1C-byte groups;1058D0/107560 define rows and names.
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t group = groups + i * 0x1c, kind = 0, rows = 0; int16_t size = 0;
        if (!ReadMove(base, group, kind)) return false;
        if (kind != 4) continue;
        if (!MoveField(base, group, 0xc, size) || size <= 0 || size > 128 || !MoveField(base, group, 0x10, rows)) return false;
        unsigned found = 0;
        for (int j = 0; j < size; ++j) {
            uint32_t flags = 0, name = 0; uint16_t animation = 0;
            if (!MoveField(base, rows, j * 0x1c + 8, flags)) return false;
            if (flags & ((1u << 8) | (1u << 23))) continue; // Ledge and jump attacks.
            if (!MoveField(base, rows, j * 0x1c, animation) || animation == 0xffff ||
                !MoveField(base, names, uint32_t(animation) * 4, name)) return false;
            const int clip = JumpClipName(base, name);
            if (clip < 0) return false;
            found |= 1u << clip;
        }
        return found == (1u << std::size(jump_clips)) - 1;
    }
    return false;
}
bool JumpIdentityRoot(uint8_t* base, uint32_t clip) {
    uint32_t track = 0, flags = 0, rotation = 0, count = 0, keys = 0;
    std::array<uint8_t, 32> root_name{};
    const std::array<uint8_t, 32> loaded_root{0xff, 0xff, 0xff, 0xff};
    std::array<int16_t, 4> quaternion{};
    const std::array<int16_t, 4> identity{32767, 0, 0, 0};
    float duration = 0;
    // Original12F84D/12F850 replaces the empty root name with the bone ID -1.
    // Flag80 stores one constant quaternion; other verified roots use two keys.
    if (!MoveField(base, clip, 0x30, root_name) || root_name != loaded_root ||
        !MoveField(base, clip, 0x58, track) || !MoveField(base, track, 4, flags) || !(flags & 1) ||
        !MoveField(base, track, 0xc, rotation)) return false;
    if (flags & 0x80) return ReadMove(base, rotation, quaternion) && quaternion == identity;
    if (!MoveField(base, clip, 0x10, duration) || !std::isfinite(duration) || duration <= 0 ||
        !ReadMove(base, rotation, count) || count != 2 || !MoveField(base, rotation, 4, keys)) return false;
    for (unsigned i = 0; i < 2; ++i) {
        float time = 0;
        if (!MoveField(base, keys, i * 12, time) || time != (i ? duration : 0.f) ||
            !MoveField(base, keys, i * 12 + 4, quaternion) || quaternion != identity) return false;
    }
    return true;
}
bool JumpRootOwner(uint8_t* base, uint32_t hero, uint32_t& tree, uint32_t& node) {
    uint32_t current = 0, flags = 0, slots = 0, first = 0, end = 0, clip = 0, secondary = 0;
    uint16_t tree_flags = 0; int16_t root_index = 0;
    return CarryUnparented(base, hero) && MoveField(base, hero, 0x54, current) && current == hero + 0x14 &&
        MoveField(base, hero, 0x10, flags) && (flags & 1) &&
        MoveField(base, hero, 0x108, root_index) && root_index < 0 &&
        MoveField(base, hero, 0xa0, slots) && ReadMove(base, slots, tree) &&
        MoveField(base, tree, 8, current) && current == hero &&
        MoveField(base, tree, 4, tree_flags) && (tree_flags & 0x1010) == 0x1010 &&
        MoveField(base, tree, 0x48, clip) && JumpIdentityRoot(base, clip) &&
        MoveField(base, tree, 0x84, secondary) && (!secondary || JumpIdentityRoot(base, secondary)) &&
        MoveField(base, tree, 0x74, first) && MoveField(base, tree, 0x78, end) && first < end &&
        ReadMove(base, first, node) && MoveField(base, node, 8, current) && current == hero;
}
bool JumpCurrent(uint8_t* base, uint32_t hero, uint32_t& tree, uint32_t& node) {
    const auto& jump = jump_launch;
    uint32_t world = 0, current = 0, flags = 0, name = 0;
    if (jump.base != base || jump.hero != hero || !ReadMove(base, 0x2dafe8, world) || world != jump.world ||
        !MoveField(base, world, 0x110, current) || current != hero || !CarryHandle(base, jump.handle, current) || current != hero ||
        !MoveField(base, hero, 0x130, current) || current != jump.body ||
        !MoveField(base, jump.body, 0x30, current) || current != 4 ||
        !MoveField(base, jump.body, 0x44, current) || current != jump.state ||
        !ReadMove(base, jump.state, current) || current != 0x28ce80 ||
        !MoveField(base, jump.state, 4, current) || current != 4 ||
        !MoveField(base, jump.state, 0x10, current) || current > 2 ||
        !MoveField(base, jump.state, 0x14, flags) || !(flags & 0x80) || (flags & 0xd084b) ||
        !JumpRootOwner(base, hero, tree, node) ||
        !MoveField(base, tree, 0x44, name) || JumpClipName(base, name) < 0) return false;
    return true;
}
bool JumpSteering(uint8_t* base, uint32_t hero, MoveVector& heading) {
    uint32_t tree = 0, node = 0; pc::ShoulderLook input{};
    return pc::ShoulderCameraEnabled() && JumpCurrent(base, hero, tree, node) && pc::ShoulderLookSnapshot(input) &&
        MinorityShoulderHeading(base, hero, heading.x, heading.z) && std::isfinite(heading.x) && std::isfinite(heading.z) &&
        std::abs(heading.x * heading.x + heading.z * heading.z - 1.f) < .001f;
}
bool JumpCommand(uint8_t* base, uint32_t body, uint32_t command) {
    uint32_t node = 0;
    if (!ReadMove(base, body, node)) return false;
    for (unsigned count = 0; count < 64 && node && node != body + 4; ++count) {
        if (node >= 4 && node - 4 == command) return true;
        if (!ReadMove(base, node, node)) return false;
    }
    return false;
}
bool MovementTime(uint8_t* base, uint32_t stack, uint32_t offset) {
    float dt = 0;
    return MoveField(base, stack, offset, dt) && std::isfinite(dt) && dt > 0 && dt <= .1f;
}
bool MovementTracing() {
    static const bool trace = [] { const char* v = diag::Environment("MR_CAMERA_TRACE"); return v && std::strcmp(v, "1") == 0; }();
    return trace;
}
void MovementTrace(unsigned kind, bool applied, uint32_t hero, uint32_t state,
                   MoveVector heading, MoveVector movement = {}, float value = 0) {
    if (!MovementTracing()) return;
    struct Sample { unsigned rows = 0, rejected = 0; std::chrono::steady_clock::time_point next{}; };
    static thread_local std::array<Sample, 12> samples;
    auto& sample = samples[kind];
    if (!applied) ++sample.rejected;
    if (sample.rows >= 64) return;
    const auto now = std::chrono::steady_clock::now();
    if (now < sample.next) return;
    sample.next = now + std::chrono::seconds(1); ++sample.rows;
    LOGR("CAMERA event=shoulder_movement kind=%u applied=%u hero=%08X state=%08X heading=(%.4f,%.4f) movement=(%.4f,%.4f) value=%.6f rejected=%u samples=64_per_kind",
         kind, unsigned(applied), hero, state, heading.x, heading.z, movement.x, movement.z, value, sample.rejected);
    sample.rejected = 0;
}
struct AnimationQueryScope {
    uint8_t* base = nullptr;
    uint32_t stack = 0, query = 0, hero = 0, body = 0, state = 0;
    uint32_t flags = 0, row = 0;
    bool changed = false, run = false;
    bool idle_fallback = false;
};
thread_local AnimationQueryScope animation_query;
struct ForwardRunSelection {
    uint8_t* base = nullptr;
    uint32_t hero = 0, body = 0, state = 0, handle = 0;
    uint32_t tree = 0, clip = 0, row = 0;
    uint64_t epoch = 0;
    bool run = false;
};
thread_local ForwardRunSelection forward_run;
struct DirectionalSelection {
    uint8_t* base = nullptr;
    uint32_t hero = 0, body = 0, state = 0, handle = 0, row = 0;
    uint64_t epoch = 0;
    float angle = 0, limit = 0;
};
thread_local DirectionalSelection directional_selection;
bool DirectionalAngle(uint8_t* base, uint32_t row, float& angle) {
    uint32_t group = 0, count = 0, descriptors = 0, indices = 0, columns = 0;
    if (!MoveField(base, row, 0x18, group) || !MoveField(base, row, 4, indices) ||
        !MoveField(base, group, 4, count) || count > 64 || !MoveField(base, group, 8, descriptors) ||
        !MoveField(base, group, 0x14, columns)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t property = 0, kind = 0, column = 0, values = 0, size = 0; int16_t index = -1;
        if (!MoveField(base, descriptors, i * 16 + 4, property)) return false;
        if (property != 0x2d) continue;
        return MoveField(base, descriptors, i * 16 + 8, kind) && kind == 13 &&
            MoveField(base, indices, i * 2, index) && index >= 0 &&
            MoveField(base, columns, i * 4, column) && MoveField(base, column, 0x10, size) && uint32_t(index) < size &&
            MoveField(base, column, 0xc, values) && MoveField(base, values, uint32_t(index) * 4, angle) &&
            std::isfinite(angle) && angle >= 0 && angle < 360;
    }
    return false;
}

bool RunTravel(uint8_t* base, uint32_t hero, uint32_t state, uint32_t body, MoveVector& movement) {
    uint32_t flags = 0, index = 0, controller = 0; int16_t heading_offset = 0; float speed = 0;
    if (!MoveField(base, hero, 0x13c, controller) || !MoveField(base, controller, 4, flags) || (flags & 0x40000) ||
        !MoveField(base, state, 8, flags) || !(flags & 0x2000) || (flags & 0xe) ||
        !MoveField(base, state, 0x64, heading_offset) || heading_offset != 0 ||
        !MoveField(base, body, 0x30, index) || index != 0 ||
        !MoveField(base, body, 0x130, flags) || (flags & 0x40) ||
        !MoveField(base, state, 0x4c, speed) || !std::isfinite(speed) || speed <= .01f ||
        !MoveField(base, state, 0x2c, movement)) return false;
    const float length = std::hypot(movement.x, movement.z);
    if (!std::isfinite(length) || length < .001f || !std::isfinite(movement.y)) return false;
    movement = {movement.x / length, 0, movement.z / length};
    return true;
}

bool RunRequested(uint8_t* base, uint32_t hero, uint32_t body, uint32_t state) {
    uint32_t handle = 0; pc::ShoulderLook input{};
    return forward_run.base == base && forward_run.hero == hero && forward_run.body == body &&
        forward_run.state == state && forward_run.run &&
        MoveField(base, hero, 0x134, handle) && handle == forward_run.handle &&
        pc::ShoulderLookSnapshot(input) && input.run_held && input.epoch == forward_run.epoch;
}

bool RunPlaybackMatches(uint8_t* base, uint32_t body, uint32_t tree, uint32_t row) {
    uint16_t animation = 0; uint32_t selected = 0, database = 0, names = 0, expected = 0, actual = 0;
    if (!ReadMove(base, row, animation) || animation == 0xffff ||
        !MoveField(base, body, 0x100, selected) || selected != animation ||
        !MoveField(base, body, 0xf4, database) || !MoveField(base, database, 0xc, names) ||
        !MoveField(base, names, uint32_t(animation) * 4, expected) ||
        !MoveField(base, tree, 0x44, actual)) return false;
    // Native107560 resolves the selected PAS name; tree+44 holds the loaded clip name.
    for (uint32_t i = 4; i < 132; ++i) {
        char a = 0, b = 0;
        if (!MoveField(base, expected, i, a) || !MoveField(base, actual, i, b) || a != b) return false;
        if (!a) return i > 4;
    }
    return false;
}

bool DirectionalGait(uint8_t* base, uint32_t tree, float& pace, bool crouch = false) {
    uint32_t name = 0, clip = 0, secondary = 0, track = 0, channel = 0, count = 0, keys = 0, flags = 0;
    float duration = 0; char text[40]{};
    if (!MoveField(base, tree, 0x44, name) || !MoveField(base, name, 4, text) ||
        !std::memchr(text, 0, sizeof(text))) return false;
    const bool nicki = !std::strcmp(text,"sist_h2h_strafe_forward") || !std::strcmp(text,"sist_h2h_strafe_left") ||
        !std::strcmp(text,"sist_h2h_strafe_right") || !std::strcmp(text,"sist_h2h_strafe_backward");
    if (
        (crouch ? std::strcmp(text,"JB_CROUCH_CREEP_FORWARD") :
         (!nicki && std::strcmp(text, "JB_ARMED_QUICK_STRAFE_F_SHOTGUN") && std::strcmp(text, "JB_ARMED_QUICK_STRAFE_L") &&
          std::strcmp(text, "JB_ARMED_QUICK_STRAFE_R") && std::strcmp(text, "JB_ARMED_QUICK_STRAFE_B"))) ||
        !MoveField(base, tree, 0x48, clip) || !MoveField(base, tree, 0x84, secondary) || (secondary && secondary != clip) ||
        !MoveField(base, clip, 0x10, duration) || !std::isfinite(duration) || duration <= 0 || duration > (nicki?1.5f:crouch?1.2f:1.f) ||
        !MoveField(base, clip, 0x58, track) || !MoveField(base, track, 4, flags) || flags != 1 ||
        !MoveField(base, track, 8, channel) || !ReadMove(base, channel, count) || count != 2 ||
        !MoveField(base, channel, 4, keys)) return false;
    std::array<float, 4> first{}, last{};
    if (!ReadMove(base, keys, first) || !MoveField(base, keys, 16, last) || first[0] != 0 || last[0] != duration ||
        first[1] != 0 || first[2] != 0 || first[3] != 0) return false;
    if(crouch){
        // Nicki's retail fallback has forward root travel even for sideways/back input.
        // Keep its authored clock and vertical motion; redirect only evaluated XZ travel.
        uint32_t bones=0;pace=1.f;
        return MoveField(base,clip,0x14,bones)&&bones==59&&duration==1.1666667461395264f&&
            last[1]==0.f&&last[3]==1.5f&&std::isfinite(last[2])&&std::abs(last[2])<.001f;
    }
    if(last[2]!=0)return false;
    if(nicki){
        uint32_t bones=0;
        // Nicki's four cardinal clips also need diagonal root redirection; retain their cadence.
        pace=1.f;
        return MoveField(base,clip,0x14,bones)&&bones==64&&
            (duration==1.399999976158142f||duration==.75f||duration==.9000000357627869f);
    }
    const float speed = std::hypot(last[1], last[3]) / duration;
    // Private backward steps use the forward gait's cadence: .666667 / .8 =
    // .833333 seconds per cycle. Slowing its clock and root together preserves
    // planted feet; other private gaits and held Run retain their original pace.
    if(shoulder_pose::Owned(base,clip)){
        pace=std::strcmp(text,"JB_ARMED_QUICK_STRAFE_B")==0?.8f:1.f;
        return std::isfinite(speed)&&std::abs(speed-5.758424675f)<.001f;
    }
    pace = 5.758424675f / speed;
    return std::isfinite(pace) && pace >= .999f && pace <= 2.2f;
}

bool LocomotionPoseRequested(uint8_t* base,uint32_t hero,uint32_t& body,uint32_t& state,bool& armed,bool crouch) {
    uint32_t index = 0, flags = 0, handle = 0, current = 0, controller = 0;
    int16_t offset = 0; float speed = 0; MoveVector heading{}, pending{}; pc::ShoulderLook input{};
    if (!pc::ShoulderCameraEnabled() || !pc::ShoulderLookSnapshot(input) || !input.keyboard_move || input.run_held ||
        !MovementState(base, hero, state, body, heading) ||
        !MoveField(base, body, 0x30, index) || index != 0 ||
        !MoveField(base, state, 8, flags) || bool(flags & 4) != crouch ||
        !MoveField(base, state, 0x64, offset) || offset != 0 ||
        !MoveField(base, body, 0x130, flags) || (flags & 0x40) ||
        !MoveField(base, state, 0x4c, speed) || !std::isfinite(speed) || speed <= .01f ||
        MinorityShoulderPendingHeading(base, hero, pending.x, pending.z) ||
        !MoveField(base, hero, 0x134, handle) || !CarryHandle(base, handle, current) || current != hero ||
        !MoveField(base,hero,0x13c,controller)||!MoveField(base,controller,4,flags))return false;
    armed=(flags&0x40000)!=0;
    return true;
}
bool DirectionalRequested(uint8_t* base,uint32_t hero,uint32_t& body,uint32_t& state,bool& armed) {
    return LocomotionPoseRequested(base,hero,body,state,armed,false);
}
bool CrouchRequested(uint8_t* base,uint32_t hero,uint32_t& body,uint32_t& state){
    bool armed=false;return LocomotionPoseRequested(base,hero,body,state,armed,true)&&armed;
}
bool DirectionalMotion(uint8_t* base, uint32_t hero, uint32_t& body, uint32_t& state,
                       uint32_t& tree, uint32_t& node, MoveVector& travel, float& pace) {
    uint32_t row=0,clip=0;bool armed=false;
    // The retail forward-only crouch needs travel correction even when the gun bit clears.
    const bool crouch=LocomotionPoseRequested(base,hero,body,state,armed,true);
    if ((!crouch&&!DirectionalRequested(base,hero,body,state,armed))||
        !JumpRootOwner(base, hero, tree, node) || !DirectionalGait(base, tree, pace,crouch) ||
        !MoveField(base,tree,0x48,clip)||(shoulder_pose::Owned(base,clip)&&!shoulder_pose::Matches(base,clip,armed))||
        !MoveField(base, body, 0xf8, row) || !RunPlaybackMatches(base, body, tree, row) ||
        !MoveField(base, state, 0x2c, travel)) return false;
    const float length = std::hypot(travel.x, travel.z);
    if (!std::isfinite(length) || length < .001f || !std::isfinite(travel.y)) return false;
    travel = {travel.x / length, 0, travel.z / length};
    return true;
}

bool UnarmedPoseSlot(uint8_t* base,uint32_t hero,uint32_t& tree,uint32_t& clip) {
    uint32_t world=0,local=0,handle=0,current=0,slots=0;
    return ReadMove(base,0x2dafe8,world)&&MoveField(base,world,0x110,local)&&local==hero&&
        MoveField(base,hero,0x134,handle)&&CarryHandle(base,handle,current)&&current==hero&&
        MoveField(base,hero,0xa0,slots)&&ReadMove(base,slots,tree)&&MoveField(base,tree,8,current)&&current==hero&&
        MoveField(base,tree,0x48,clip);
}
bool UnarmedPoseName(uint8_t* base,uint32_t body,uint32_t row,char (&name)[40]) {
    uint32_t database=0,names=0,text=0;uint16_t selected=0;
    return ReadMove(base,row,selected)&&selected!=0xffff&&MoveField(base,body,0xf4,database)&&
        MoveField(base,database,0xc,names)&&MoveField(base,names,uint32_t(selected)*4,text)&&
        MoveField(base,text,4,name)&&std::memchr(name,0,sizeof(name));
}

struct TurnSample {uint8_t* base=nullptr;uint32_t hero=0,body=0,state=0,stack=0;MoveVector before{};};
struct TurnPlayback {
    uint8_t* base=nullptr;uint32_t world=0,hero=0,handle=0,body=0,state=0,tree=0,original=0,variant=0;
    uint32_t flags=0;int16_t repeats=0;float phase=0,rate=1,quiet=0;int direction=0;char name[40]{};
};
thread_local TurnSample turn_sample;
thread_local TurnPlayback turn_playback;
thread_local uint32_t turn_reload_stack=0;
void RememberTurn(uint8_t* base,uint32_t hero,uint32_t body,uint32_t state,uint32_t stack){
    MoveVector before{};turn_sample={};
    if(MoveField(base,hero,0x34,before)&&std::isfinite(before.x)&&std::isfinite(before.z))
        turn_sample={base,hero,body,state,stack,before};
}
bool TurnFamily(uint8_t* base,uint32_t body){
    // Check only at pivot entry; world-address reuse cannot retain a prior rig's admission.
    uint32_t database=0,count=0,groups=0,names=0;
    if(!MoveField(base,body,0xf4,database))return false;
    if(!MoveField(base,database,0x10,count)||count>64||!MoveField(base,database,0x14,groups)||
       groups>UINT32_MAX-count*0x1c||!MoveField(base,database,0xc,names))return false;
    constexpr const char* family[]={"JB_ARMED_QUICK_STRAFE_F_SHOTGUN","JB_ARMED_QUICK_STRAFE_L","JB_ARMED_QUICK_STRAFE_R","JB_ARMED_QUICK_STRAFE_B"};
    for(uint32_t i=0;i<count;++i){uint32_t group=groups+i*0x1c,kind=0,rows=0;int16_t size=0;
        if(!ReadMove(base,group,kind))return false;if(kind)continue;
        if(!MoveField(base,group,0xc,size)||size<=0||size>1024||!MoveField(base,group,0x10,rows)||rows>UINT32_MAX-uint32_t(size)*0x1c)return false;
        unsigned found=0;
        for(int j=0;j<size;++j){uint16_t id=0;uint32_t text=0;char name[40]{};
            if(!ReadMove(base,rows+j*0x1c,id)||id==0xffff||!MoveField(base,names,id*4,text)||!MoveField(base,text,4,name))return false;
            if(!std::memchr(name,0,sizeof(name)))continue;
            for(char& c:name)if(c>='a'&&c<='z')c-=32;
            for(unsigned k=0;k<4;++k)if(!std::strcmp(name,family[k]))found|=1u<<k;
        }
        return found==15;
    }
    return false;
}
bool ReloadTurn(X86Context& ctx,uint8_t* base,uint32_t tree,uint32_t hero,uint32_t clip,uint32_t flags,float phase,int16_t repeats,float rate){
    uint32_t name=0;std::array<uint8_t,0x1000> scratch{};
    if(!MoveField(base,tree,0x44,name)||ctx.esp<scratch.size()||!ReadMove(base,ctx.esp-uint32_t(scratch.size()),scratch))return false;
    const uint32_t top=ctx.esp-0x40,object=ctx.esp-0x20;
    auto call=ctx;call.ecx=hero;call.esp=top-28;
    const uint32_t args[]{0xffffffe4u,0,object,clip,0,flags,uint32_t(int32_t(repeats))};
    std::memcpy(base+call.esp,args,sizeof(args));std::memcpy(base+call.esp+16,&phase,4);std::memcpy(base+object,&name,4);
    turn_reload_stack=call.esp;
    x86_icall(call,base,0x2b9c0);
    turn_reload_stack=0;
    std::memcpy(base+ctx.esp-uint32_t(scratch.size()),scratch.data(),scratch.size());
    uint32_t current=0,actual=0;
    const bool applied=call.esp==top&&UnarmedPoseSlot(base,hero,current,actual)&&current==tree&&actual==clip;
    if(applied)std::memcpy(base+tree+0x5c,&rate,4);
    return applied;
}
void TurnPose(X86Context& ctx,uint8_t* base,uint32_t hero,uint32_t body,uint32_t state,bool block){
    uint32_t world=0,current=0,handle=0,tree=0,clip=0,secondary=0,flags=0;MoveVector after{},heading{};pc::ShoulderLook input{};
    if(!ReadMove(base,0x2dafe8,world)||!MoveField(base,world,0x110,current)||current!=hero)return;
    const auto sample=turn_sample;turn_sample={};
    if(!MoveField(base,hero,0x134,handle)||!CarryHandle(base,handle,current)||current!=hero||
       !MoveField(base,hero,0x130,current)||current!=body||
       !MoveField(base,body,0x30,current)||current!=(block?0x24u:0u)||
       !MoveField(base,body,block?0xc4:0x34,current)||current!=state||
       !ReadMove(base,state,current)||current!=(block?0x28c920u:0x28cc8cu)||
       !UnarmedPoseSlot(base,hero,tree,clip)) {turn_playback={};return;}
    auto& saved=turn_playback;
    const bool owned=saved.base==base&&saved.world==world&&saved.hero==hero&&saved.handle==handle&&saved.body==body&&
        saved.state==state&&saved.tree==tree&&saved.variant==clip&&shoulder_pose::TurnOwned(base,clip);
    if(!owned)saved={};
    float speed=0;int16_t offset=0;MoveVector pending{};
    bool eligible=pc::ShoulderCameraEnabled()&&pc::ShoulderLookSnapshot(input)&&!input.run_held&&
        CarryUnparented(base,hero)&&MoveField(base,hero,0x54,current)&&current==hero+0x14&&
        MoveField(base,tree,0x84,secondary)&&!secondary&&
        MinorityShoulderHeading(base,hero,heading.x,heading.z)&&
        MoveField(base,hero,0x34,after)&&std::isfinite(after.x)&&std::isfinite(after.z)&&
        !MinorityShoulderPendingHeading(base,hero,pending.x,pending.z);
    if(block)eligible=eligible&&MoveField(base,state,8,current)&&!current;
    else eligible=eligible&&MovementOwner(base,hero,state,body,heading)&&
        MoveField(base,state,0x4c,speed)&&std::isfinite(speed)&&speed<=.01f&&speed>=0&&
        MoveField(base,state,0x64,offset)&&!offset&&MoveField(base,body,0x130,flags)&&!(flags&0x40);
    float delta=0;
    if(eligible&&sample.base==base&&sample.hero==hero&&sample.body==body&&sample.state==state&&sample.stack==ctx.esp)
        delta=std::remainder(std::atan2(after.x,after.z)-std::atan2(sample.before.x,sample.before.z),6.28318530718f);
    const int direction=std::abs(delta)>.001f?(delta>0?1:-1):0;
    if(!direction){
        float dt=0;
        if(owned&&eligible&&MoveField(base,ctx.esp,block?0x38:0x1c,dt)&&std::isfinite(dt)&&dt>0&&dt<=.1f){
            // Mouse publications can leave quiet frames between small turns; keep one gesture through them.
            saved.quiet+=dt;if(saved.quiet<.12f)return;
        }
        if(owned&&ReloadTurn(ctx,base,tree,hero,saved.original,saved.flags,saved.phase,saved.repeats,saved.rate))saved={};
        return;
    }
    if(owned)saved.quiet=0;
    if(owned&&saved.direction==direction)return;
    TurnPlayback next=saved;
    if(!owned){
        uint32_t name=0;uint16_t clock_flags=0;float duration=0;
        next={};next.base=base;next.world=world;next.hero=hero;next.handle=handle;next.body=body;next.state=state;next.tree=tree;next.original=clip;
        if(!MoveField(base,tree,0x44,name)||!MoveField(base,name,4,next.name)||!std::memchr(next.name,0,sizeof(next.name))||
           !MoveField(base,tree,0x60,clock_flags)||(clock_flags&2)||
           !MoveField(base,tree,0x50,next.phase)||!MoveField(base,tree,0x58,duration)||
           !std::isfinite(next.phase)||!std::isfinite(duration)||next.phase<0||next.phase>duration||duration<=0||
           !MoveField(base,tree,0x5c,next.rate)||!std::isfinite(next.rate)||next.rate<=0||
           !MoveField(base,tree,0x64,next.repeats))return;
        next.flags=clock_flags&~0x400u;
        for(char& c:next.name)if(c>='a'&&c<='z')c-=32;
        // Nicki's exact original idle bytes are checked by TurnClip before admission.
        if(!TurnFamily(base,body)&&std::strncmp(next.name,"NIKI_",5))return;
    }
    const uint32_t variant=shoulder_pose::TurnClip(base,next.original,next.name,direction);
    if(!variant||!ReloadTurn(ctx,base,tree,hero,variant,next.flags|4u,0.f,-1,1.f))return;
    next.variant=variant;next.direction=direction;saved=next;
}

void DirectionalRootPose(X86Context& ctx, uint8_t* base, uint32_t tree, uint32_t previous) {
    uint32_t hero = 0, body = 0, state = 0, active = 0, node = 0;
    MoveVector travel{}, old_position{}, new_position{}; float pace = 0, dt = 0;
    if (!MoveField(base, ctx.esi, 8, hero) || ctx.ebp != hero + 0x14 || !(ctx.ebx & 0xff) ||
        !DirectionalMotion(base, hero, body, state, active, node, travel, pace) || active != tree || node != ctx.esi ||
        !MoveField(base, tree, 0x54, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !MoveField(base, previous, 0x30, old_position) || !MoveField(base, ctx.ebp, 0x30, new_position)) return;
    const float distance = std::hypot(new_position.x - old_position.x, new_position.z - old_position.z);
    if (!std::isfinite(distance) || !std::isfinite(old_position.x) || !std::isfinite(old_position.z)) return;
    const float x = old_position.x + travel.x * distance, z = old_position.z + travel.z * distance;
    if (!std::isfinite(x) || !std::isfinite(z)) return;
    // Native pose interpolation keeps its brief ramp. Only its evaluated XZ heading
    // follows the held keys, before original displacement/velocity/collision consumers.
    std::memcpy(base + ctx.ebp + 0x30, &x, 4);
    std::memcpy(base + ctx.ebp + 0x38, &z, 4);
    MovementTrace(11, true, hero, state, travel, {x - old_position.x, 0, z - old_position.z}, pace);
}

void RunRootPose(X86Context& ctx, uint8_t* base, uint32_t tree, uint32_t previous) {
    if (!pc::ShoulderCameraEnabled() || !forward_run.run) return;
    uint32_t hero = 0, slots = 0, current = 0, clip = 0, row = 0, first = 0, end = 0, node = 0;
    uint32_t flags = 0; int16_t root_index = 0; uint16_t tree_flags = 0; float dt = 0;
    MoveVector view{}, travel{}, pending{}, old_position{}, new_position{}, old_forward{};
    const auto& run = forward_run;
    if (!MoveField(base, ctx.esi, 8, hero) || hero != run.hero || ctx.ebp != hero + 0x14 || !(ctx.ebx & 0xff) ||
        !RunRequested(base, hero, run.body, run.state) || !MovementOwner(base, hero, run.state, run.body, view) ||
        !RunTravel(base, hero, run.state, run.body, travel) || MinorityShoulderPendingHeading(base, hero, pending.x, pending.z) ||
        !MoveField(base, hero, 0x10, flags) || !(flags & 1) ||
        !MoveField(base, hero, 0x108, root_index) || root_index >= 0 ||
        !MoveField(base, hero, 0xa0, slots) || !ReadMove(base, slots, current) || current != tree || tree != run.tree ||
        !MoveField(base, tree, 8, current) || current != hero ||
        !MoveField(base, tree, 4, tree_flags) || (tree_flags & 0x1010) != 0x1010 ||
        !MoveField(base, tree, 0x48, clip) || !clip || clip != run.clip ||
        !MoveField(base, run.body, 0xf8, row) || !row || row != run.row ||
        !MoveField(base, tree, 0x74, first) || !MoveField(base, tree, 0x78, end) || first >= end ||
        !ReadMove(base, first, node) || node != ctx.esi ||
        !MoveField(base, tree, 0x54, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !MoveField(base, previous, 0x20, old_forward) || !MoveField(base, previous, 0x30, old_position) ||
        !MoveField(base, ctx.ebp, 0x30, new_position)) {
        MovementTrace(5, false, hero, run.state, travel); return;
    }
    const float length = std::hypot(old_forward.x, old_forward.z);
    const float dx = new_position.x - old_position.x, dz = new_position.z - old_position.z;
    if (!std::isfinite(length) || length < .001f || !std::isfinite(dx) || !std::isfinite(dz) ||
        !std::isfinite(new_position.y) || !std::isfinite(old_position.y)) return;
    const float cosine = (old_forward.x * travel.x + old_forward.z * travel.z) / length;
    const float sine = (old_forward.z * travel.x - old_forward.x * travel.z) / length;
    const float x = old_position.x + cosine * dx + sine * dz;
    const float z = old_position.z - sine * dx + cosine * dz;
    if (!std::isfinite(x) || !std::isfinite(z)) return;
    // Correct the evaluated pose before native delta/velocity and collision consume it.
    // Preserve the authored distance, vertical motion and bounded actor rotation.
    std::memcpy(base + ctx.ebp + 0x30, &x, 4);
    std::memcpy(base + ctx.ebp + 0x38, &z, 4);
    MovementTrace(5, true, hero, run.state, travel, {x - old_position.x, 0, z - old_position.z}, std::hypot(dx, dz));
}
void CarryRootPose(X86Context& ctx, uint8_t* base, uint32_t tree, uint32_t previous) {
    if (!pc::ShoulderCameraEnabled()) return;
    uint32_t hero = 0, body = 0, state = 0, active_tree = 0, node = 0, index = 0;
    MoveVector heading{}, travel{}, old_forward{}, old_position{}, new_position{};
    float dt = 0;
    if (!MoveField(base, ctx.esi, 8, hero) || !MoveField(base, hero, 0x130, body) ||
        !MoveField(base, body, 0x30, index) || index != 0x12) return;
    if (ctx.ebp != hero + 0x14 || !(ctx.ebx & 0xff) ||
        !CarryMotion(base, hero, body, state, active_tree, node, heading, travel) || active_tree != tree || node != ctx.esi ||
        !MoveField(base, tree, 0x54, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !MoveField(base, previous, 0x20, old_forward) || !MoveField(base, previous, 0x30, old_position) ||
        !MoveField(base, ctx.ebp, 0x30, new_position)) {
        MovementTrace(7, false, hero, state, heading, travel); return;
    }
    const float length = std::hypot(old_forward.x, old_forward.z);
    const float dx = new_position.x - old_position.x, dz = new_position.z - old_position.z;
    if (!std::isfinite(length) || length < .001f || !std::isfinite(dx) || !std::isfinite(dz) ||
        !std::isfinite(new_position.y) || !std::isfinite(old_position.y)) return;
    const float cosine = (old_forward.x * travel.x + old_forward.z * travel.z) / length;
    const float sine = (old_forward.z * travel.x - old_forward.x * travel.z) / length;
    const float x = old_position.x + cosine * dx + sine * dz;
    const float z = old_position.z - sine * dx + cosine * dz;
    if (!std::isfinite(x) || !std::isfinite(z)) return;
    // The authored forward-only carry gait keeps its native clock and distance.
    // Reproject only evaluated XZ before native displacement/collision and target attachment.
    std::memcpy(base + ctx.ebp + 0x30, &x, 4);
    std::memcpy(base + ctx.ebp + 0x38, &z, 4);
    MovementTrace(7, true, hero, state, heading, {x - old_position.x, 0, z - old_position.z}, std::hypot(dx, dz));
}
void JumpRootPose(X86Context& ctx, uint8_t* base, uint32_t tree, uint32_t previous) {
    if (!jump_launch.base) return;
    uint32_t hero = 0, active_tree = 0, node = 0;
    MoveVector old_forward{}, old_position{}, new_position{}; float dt = 0;
    if (!MoveField(base, ctx.esi, 8, hero) || hero != jump_launch.hero ||
        ctx.ebp != hero + 0x14 || !(ctx.ebx & 0xff) ||
        !JumpCurrent(base, hero, active_tree, node) || tree != active_tree || ctx.esi != node ||
        !MoveField(base, tree, 0x54, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !MoveField(base, previous, 0x20, old_forward) || !MoveField(base, previous, 0x30, old_position) ||
        !MoveField(base, ctx.ebp, 0x30, new_position)) return;
    const float length = std::hypot(old_forward.x, old_forward.z);
    const float dx = new_position.x - old_position.x, dz = new_position.z - old_position.z;
    if (!std::isfinite(length) || length < .001f || !std::isfinite(dx) || !std::isfinite(dz) ||
        !std::isfinite(new_position.y) || !std::isfinite(old_position.y)) return;
    const auto forward = jump_launch.forward;
    const float cosine = (old_forward.x * forward.x + old_forward.z * forward.z) / length;
    const float sine = (old_forward.z * forward.x - old_forward.x * forward.z) / length;
    const float x = old_position.x + cosine * dx + sine * dz;
    const float z = old_position.z - sine * dx + cosine * dz;
    if (!std::isfinite(x) || !std::isfinite(z)) return;
    // Launch frame belongs to this jump, not an input epoch: finish its original
    // trajectory through pause/focus or mode changes. Fresh input gates steering only.
    std::memcpy(base + ctx.ebp + 0x30, &x, 4);
    std::memcpy(base + ctx.ebp + 0x38, &z, 4);
    MovementTrace(9, true, hero, jump_launch.state, forward, {x - old_position.x, 0, z - old_position.z}, std::hypot(dx, dz));
}
}

void MinorityShoulderMovementBasis(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled()) return;
    uint32_t camera = 0, chase = 0, world = 0, hero = 0, state = 0, body = 0;
    MoveVector heading{}, travel{};
    uint32_t tree = 0, node = 0;
    std::array<float, 16> basis{};
    if (!MoveField(base, ctx.esp, 8, camera) || camera != ctx.esi ||
        !ReadMove(base, 0x2dbd1c, chase) || camera != chase ||
        !ReadMove(base, 0x2dafe8, world) || !MoveField(base, world, 0x110, hero) ||
        (!MovementState(base, hero, state, body, heading) &&
         !CarryMotion(base, hero, body, state, tree, node, heading, travel) &&
         !JumpSteering(base, hero, heading)) || !MoveField(base, camera, 0x47c, basis)) {
        MovementTrace(0, false, hero, state, heading); return;
    }
    // The unframed view heading drives movement, never the actor or shoulder look offset.
    basis[0] = heading.z; basis[1] = 0; basis[2] = -heading.x; basis[3] = 0;
    basis[4] = 0; basis[5] = 1; basis[6] = 0; basis[7] = 0;
    basis[8] = heading.x; basis[9] = 0; basis[10] = heading.z; basis[11] = 0;
    std::memcpy(base + camera + 0x47c, basis.data(), sizeof(basis));
    MovementTrace(0, true, hero, state, heading);
}

void MinorityShoulderJumpCapture(X86Context& ctx, uint8_t* base) {
    uint32_t world = 0, local = 0, body = 0, current = 0, handle = 0, controller = 0, flags = 0, tree = 0, node = 0;
    if (!ReadMove(base, 0x2dafe8, world) || !MoveField(base, world, 0x110, local) || local != ctx.ebx) return;
    jump_launch = {}; // Only the local hero's accepted new jump command resets ownership.
    pc::ShoulderLook input{}; MoveVector heading{}, forward{}; uint16_t command_flags = 0;
    if (!pc::ShoulderCameraEnabled() || !pc::ShoulderLookSnapshot(input) ||
        !MoveField(base, local, 0x134, handle) || !CarryHandle(base, handle, current) || current != local ||
        !MoveField(base, local, 0x130, body) || !MoveField(base, body, 0x30, current) || current != 4 ||
        !MoveField(base, body, 0x44, current) || current != ctx.esi ||
        !ReadMove(base, ctx.esi, current) || current != 0x28ce80 ||
        !MoveField(base, ctx.esi, 4, current) || current != 4 || !JumpCommand(base, body, ctx.edi) ||
        !ReadMove(base, ctx.edi, current) || current != 0x287510 ||
        !MoveField(base, ctx.edi, 0xc, current) || current != 4 ||
        !MoveField(base, ctx.edi, 0x1c, command_flags) || (command_flags != 0 && command_flags != 4) ||
        !MoveField(base, ctx.edi, 0x20, current) || current || !MoveField(base, ctx.edi, 0x24, current) || current ||
        !CarryUnparented(base, local) || !MoveField(base, local, 0x54, current) || current != local + 0x14 ||
        !MoveField(base, local, 0x13c, controller) || !MoveField(base, controller, 4, flags) ||
        !JumpFamily(base, body) || !JumpRootOwner(base, local, tree, node) ||
        !MinorityShoulderHeading(base, local, heading.x, heading.z)) return;
    // Original118DF4 snaps only directional, unarmed jumps. Other ordinary jumps
    // keep their existing root frame; air steering remains the native state+4C velocity.
    if (!MoveField(base, command_flags == 4 && !(flags & 0x40000) ? ctx.edi : local,
                   command_flags == 4 && !(flags & 0x40000) ? 0x10 : 0x34, forward)) return;
    const float length = std::hypot(forward.x, forward.z);
    if (!std::isfinite(length) || length < .001f || !std::isfinite(forward.y)) return;
    // Validate the outgoing root before suppressing the snap: native playback may
    // retain it as the secondary blend while publishing the verified jump clip.
    jump_launch = {base, local, world, handle, body, ctx.esi, ctx.edi, ctx.esp,
                   {forward.x / length, 0, forward.z / length}};
}

bool MinorityShoulderJumpSnap(X86Context& ctx, uint8_t* base) {
    const auto& jump = jump_launch;
    return jump.base == base && jump.hero == ctx.ebx && jump.state == ctx.esi &&
        jump.command == ctx.edi && jump.stack == ctx.esp;
}

void MinorityShoulderJumpFacing(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, body = 0; MoveVector heading{}; float dt = 0;
    //11A2BC popped ESI/EBX: remaining updateSP holds saved EDI and state at+4.
    if (!MoveField(base, ctx.esp, 0x44, hero) || hero != jump_launch.hero ||
        !MoveField(base, ctx.esp, 0x48, body) || body != jump_launch.body || ctx.ecx != jump_launch.state ||
        !MoveField(base, ctx.esp, 0x4c, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !JumpSteering(base, hero, heading)) return;
    std::array<uint8_t, 0x400> scratch{};
    if (ctx.esp < scratch.size() || !ReadMove(base, ctx.esp - uint32_t(scratch.size()), scratch)) return;
    const uint32_t top = ctx.esp - 0x40, direction = ctx.esp - 0x20;
    auto call = ctx; call.ecx = body; call.esp = top - 20;
    const uint32_t arguments[]{0xfffffff0u, hero, direction};
    std::memcpy(base + call.esp, arguments, sizeof(arguments));
    std::memcpy(base + call.esp + 12, &dt, 4);
    const float rate = 3.5f;
    std::memcpy(base + call.esp + 16, &rate, 4);
    std::memcpy(base + direction, &heading, sizeof(heading));
    x86_icall(call, base, 0x1076b0);
    std::memcpy(base + ctx.esp - uint32_t(scratch.size()), scratch.data(), scratch.size());
    MovementTrace(8, call.esp == top, hero, jump_launch.state, heading, jump_launch.forward, dt);
}

void MinorityShoulderCarryFacing(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled()) return;
    uint32_t hero = 0, body = 0, state = 0, tree = 0, node = 0, direction = 0;
    MoveVector heading{}, travel{}, scratch{}; float rate = 0;
    if (!ReadMove(base, ctx.esp, hero) ||
        !CarryMotion(base, hero, body, state, tree, node, heading, travel) || body != ctx.ecx ||
        !MoveField(base, ctx.esp, 4, direction) || direction != state + 0x20 ||
        !MovementTime(base, ctx.esp, 8) || !MoveField(base, ctx.esp, 0xc, rate) || rate != 4.f ||
        !MoveField(base, ctx.esp, 0x2c, scratch)) {
        MovementTrace(6, false, hero, state, heading); return;
    }
    // Stable11FA32's caller local at updateSP+1C is dead on11FA37->11FD4F.
    // Substitute its address, preserving state+20 travel and native dt/rate/CPU flags.
    const uint32_t replacement = ctx.esp + 0x2c;
    std::memcpy(base + replacement, &heading, sizeof(heading));
    std::memcpy(base + ctx.esp + 4, &replacement, sizeof(replacement));
    MovementTrace(6, true, hero, state, heading, travel, rate);
}

void MinorityShoulderLocomotionFacing(X86Context& ctx, uint8_t* base) {
    uint32_t pose_tree=0,pose_clip=0,pose_flags=0,pose_body=0,pose_state=0;
    if((pc::ShoulderCameraEnabled()||shoulder_pose::Active(base))&&UnarmedPoseSlot(base,ctx.ebp,pose_tree,pose_clip)&&
       MoveField(base,ctx.ebp,0x130,pose_body)&&MoveField(base,pose_body,0x30,pose_flags)&&pose_flags==0&&
       MoveField(base,pose_body,0x34,pose_state)&&pose_state==ctx.esi){
        bool armed=false;
        const bool wanted=DirectionalRequested(base,ctx.ebp,pose_body,pose_state,armed);
        const bool crouch=CrouchRequested(base,ctx.ebp,pose_body,pose_state);
        bool refresh=(shoulder_pose::Owned(base,pose_clip)&&(!wanted||!shoulder_pose::Matches(base,pose_clip,armed)))||
            (shoulder_pose::CrouchOwned(base,pose_clip)&&!crouch);
        uint32_t name=0;char text[40]{};
        if(!shoulder_pose::Owned(base,pose_clip)&&!shoulder_pose::CrouchOwned(base,pose_clip)&&(wanted||crouch)&&
           MoveField(base,pose_tree,0x44,name)&&MoveField(base,name,4,text)&&std::memchr(text,0,sizeof(text)))
            refresh=crouch?(TurnFamily(base,pose_body)&&shoulder_pose::CrouchClip(base,pose_clip,text)!=0):
                shoulder_pose::Clip(base,pose_clip,text,armed)!=0;
        if(refresh){const uint8_t value=1;std::memcpy(base+pose_state+0x6b,&value,1);}
    }
    if (!pc::ShoulderCameraEnabled()) { forward_run = {}; return; }
    uint32_t body = 0;
    MoveVector heading{}, previous{};
    if (!MoveField(base, ctx.esp, 0x30, body) || !MovementTime(base, ctx.esp, 0x34) ||
        !MovementOwner(base, ctx.ebp, ctx.esi, body, heading) ||
        !MoveField(base, ctx.esi, 0x3c, previous)) {
        MovementTrace(1, false, ctx.ebp, ctx.esi, heading); return;
    }
    MoveVector pending{}, travel{}, locked{};
    const bool preparing = MinorityShoulderPendingHeading(base, ctx.ebp, pending.x, pending.z) &&
        std::isfinite(pending.x) && std::isfinite(pending.z) &&
        std::abs(pending.x * pending.x + pending.z * pending.z - 1.0f) < .001f;
    uint32_t handle = 0; bool run = false;
    pc::ShoulderLook input{};
    const bool run_held = pc::ShoulderLookSnapshot(input) && input.run_held;
    if (preparing) heading = pending;
    else if (run_held && RunTravel(base, ctx.ebp, ctx.esi, body, travel)) {
        heading = travel;
        run = true;
    } else if (MinorityShoulderLockHeading(base, ctx.ebp, locked.x, locked.z) &&
        std::isfinite(locked.x) && std::isfinite(locked.z) &&
        std::abs(locked.x * locked.x + locked.z * locked.z - 1.0f) < .001f) heading = locked;
    if (MoveField(base, ctx.ebp, 0x134, handle)) {
        const bool same = forward_run.base == base && forward_run.hero == ctx.ebp &&
            forward_run.body == body && forward_run.state == ctx.esi && forward_run.handle == handle &&
            forward_run.epoch == input.epoch;
        uint8_t refresh = 0;
        if ((!same || forward_run.run != run) && MoveField(base, ctx.esi, 0x6b, refresh)) {
            // The native early-out compares world movement, not facing: held input needs this
            // one refresh when held Run or native locomotion eligibility changes.
            refresh = 1;
            std::memcpy(base + ctx.esi + 0x6b, &refresh, 1);
        }
        const auto previous_run = forward_run;
        forward_run = {base, ctx.ebp, body, ctx.esi, handle, 0, 0, 0, input.epoch, run};
        if (same && run && previous_run.run) {
            forward_run.tree = previous_run.tree; forward_run.clip = previous_run.clip; forward_run.row = previous_run.row;
        }
    }
    // Native movement stays in +2C; +3C is the independent facing request.
    std::memcpy(base + ctx.esi + 0x3c, &heading, sizeof(heading));
    if (MovementTracing()) {
        MoveVector movement{}; float dt = 0;
        MoveField(base, ctx.esi, 0x2c, movement); MoveField(base, ctx.esp, 0x34, dt);
        MovementTrace(1, true, ctx.ebp, ctx.esi, heading, movement, dt);
    }
}

bool MinorityShoulderLocomotionSnap(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled()) return false;
    uint32_t body = 0;
    MoveVector heading{};
    // Preserve the native directional-animation angle instead of rotating with dt=100.
    const bool skip = MoveField(base, ctx.esp, 0x10c8, body) && MovementTime(base, ctx.esp, 0x10cc) &&
        MovementOwner(base, ctx.ebx, ctx.edi, body, heading);
    MovementTrace(2, skip, ctx.ebx, ctx.edi, heading);
    return skip;
}

void MinorityShoulderLocomotionTurn(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled() || ctx.esi < 0x3c) return;
    uint32_t actor = 0, direction = 0, tuning = 0;
    float rate = 0;
    MoveVector heading{};
    if (!ReadMove(base, ctx.esp, actor) || actor != ctx.ebp ||
        !MoveField(base, ctx.esp, 4, direction) || direction != ctx.esi ||
        !MovementTime(base, ctx.esp, 8) || !MoveField(base, ctx.esp, 0xc, rate) ||
        !MovementOwner(base, actor, ctx.esi - 0x3c, ctx.edi, heading)) {
        MovementTrace(3, false, actor, ctx.esi - 0x3c, heading); return;
    }
    if (rate == -1 && (!MoveField(base, actor, 0x140, tuning) || !MoveField(base, tuning, 0x3c, rate))) return;
    if (!std::isfinite(rate) || rate < 0) return;
    // Native rotate_body uses quaternion half-angles: 3.5 means at most 7 radians/s.
    rate = std::min(rate, 3.5f);
    std::memcpy(base + ctx.esp + 0xc, &rate, sizeof(rate));
    RememberTurn(base,actor,ctx.edi,ctx.esi-0x3c,ctx.esp+16);
    MovementTrace(3, true, actor, ctx.esi - 0x3c, heading, {}, rate);
}

void MinorityShoulderCrouchTurnPermission(X86Context& ctx, uint8_t* base) {
    if (ctx.eax || !pc::ShoulderCameraEnabled()) return;
    uint32_t flags = 0, controller = 0; int16_t offset = 0; float speed = 0;
    MoveVector heading{}; pc::ShoulderLook input{};
    if (!pc::ShoulderLookSnapshot(input) || !MovementTime(base, ctx.esp, 0x1c) ||
        !MovementOwner(base, ctx.ebp, ctx.esi, ctx.edi, heading) ||
        !MoveField(base, ctx.esi, 8, flags) || (flags & 6) != 6 ||
        !MoveField(base, ctx.esi, 0x64, offset) || offset ||
        !MoveField(base, ctx.esi, 0x4c, speed) || !std::isfinite(speed) || speed <= .01f ||
        !MoveField(base, ctx.ebp, 0x13c, controller) ||
        !MoveField(base, controller, 4, flags) || !(flags & 0x40000)) return;
    // The no-aim-command branch otherwise discards the existing shoulder facing request.
    ctx.eax = 1;
}

bool MinorityShoulderBlockFacing(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, body = 0, state = 0, world = 0, current = 0, handle = 0, tuning = 0;
    MoveVector heading{}; pc::ShoulderLook input{}; float dt = 0, rate = 0;
    if (!pc::ShoulderCameraEnabled() || !pc::ShoulderLookSnapshot(input) ||
        !MoveField(base, ctx.esp, 0x30, hero) || !MoveField(base, ctx.esp, 0x34, body) ||
        !MoveField(base, ctx.esp, 4, state) ||
        !MoveField(base, ctx.esp, 0x38, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !ReadMove(base, 0x2dafe8, world) || !MoveField(base, world, 0x110, current) || current != hero ||
        !MoveField(base, hero, 0x134, handle) || !CarryHandle(base, handle, current) || current != hero ||
        !MoveField(base, hero, 0x130, current) || current != body ||
        !MoveField(base, body, 0x30, current) || current != 0x24 ||
        !MoveField(base, body, 0xc4, current) || current != state ||
        !ReadMove(base, state, current) || current != 0x28c920 ||
        !MoveField(base, state, 4, current) || current != 0x24 ||
        !MoveField(base, state, 8, current) || current || !CarryUnparented(base, hero) ||
        !MoveField(base, hero, 0x54, current) || current != hero + 0x14 ||
        !MoveField(base, hero, 0x140, tuning) || !MoveField(base, tuning, 0x3c, rate) ||
        !std::isfinite(rate) || rate < 0 ||
        !MinorityShoulderHeading(base, hero, heading.x, heading.z) ||
        !std::isfinite(heading.x) || !std::isfinite(heading.z) ||
        std::abs(heading.x * heading.x + heading.z * heading.z - 1.f) >= .001f) return false;
    std::array<uint8_t, 0x400> scratch{};
    if (ctx.esp < scratch.size() || !ReadMove(base, ctx.esp - uint32_t(scratch.size()), scratch)) return false;
    const uint32_t top = ctx.esp - 0x40, direction = ctx.esp - 0x20;
    auto call = ctx; call.ecx = body; call.esp = top - 20;
    const uint32_t arguments[]{0xfffffff0u, hero, direction};
    std::memcpy(base + call.esp, arguments, sizeof(arguments));
    std::memcpy(base + call.esp + 12, &dt, 4);
    rate = std::min(rate, 3.5f);
    std::memcpy(base + call.esp + 16, &rate, 4);
    std::memcpy(base + direction, &heading, sizeof(heading));
    // Stable block follows the camera; native target ownership and hit reactions stay intact.
    RememberTurn(base,hero,body,state,ctx.esp);
    x86_icall(call, base, 0x1076b0);
    std::memcpy(base + ctx.esp - uint32_t(scratch.size()), scratch.data(), scratch.size());
    return true;
}

void MinorityShoulderNormalTurnPose(X86Context& ctx,uint8_t* base){
    uint32_t state=0;
    if(MoveField(base,ctx.edi,0x34,state))TurnPose(ctx,base,ctx.ebp,ctx.edi,state,false);
}
void MinorityShoulderBlockTurnPose(X86Context& ctx,uint8_t* base){
    uint32_t hero=0,body=0,state=0;
    if(MoveField(base,ctx.esp,0x30,hero)&&MoveField(base,ctx.esp,0x34,body)&&MoveField(base,ctx.esp,4,state))
        TurnPose(ctx,base,hero,body,state,true);
}

void MinorityShoulderAnimationRefresh(X86Context& ctx, uint8_t* base) {
    const auto& selected = directional_selection;
    if (!pc::ShoulderCameraEnabled() || selected.base != base || ctx.edi != selected.state) return;
    uint32_t hero = 0, body = 0, handle = 0, row = 0, flags = 0;
    float angle = 0, speed = 0; uint8_t refresh = 0; MoveVector heading{}; pc::ShoulderLook input{};
    if (!MoveField(base, ctx.esp, 0x10c4, hero) || hero != selected.hero ||
        !MoveField(base, ctx.esp, 0x10c8, body) || body != selected.body ||
        !MovementTime(base, ctx.esp, 0x10cc) || !MovementOwner(base, hero, ctx.edi, body, heading) ||
        !MoveField(base, hero, 0x134, handle) || handle != selected.handle ||
        !MoveField(base, body, 0xf8, row) || row != selected.row ||
        !MoveField(base, ctx.edi, 8, flags) || (flags & 2) ||
        !MoveField(base, ctx.edi, 0x4c, speed) || !std::isfinite(speed) || speed <= .01f ||
        !MoveField(base, ctx.edi, 0x38, angle) || !std::isfinite(angle) || std::abs(angle) > 180.01f ||
        !MoveField(base, ctx.edi, 0x6b, refresh) ||
        !pc::ShoulderLookSnapshot(input) || input.epoch != selected.epoch ||
        RunRequested(base, hero, body, ctx.edi)) return;
    // Native early-out tracks world movement, but bounded turning changes the strafe sector
    // even with unchanged keys. Requery only at an authored sector boundary, preserving phase.
    if (std::abs(std::remainder(angle - selected.angle, 360.f)) > selected.limit + .001f) {
        refresh = 1;
        std::memcpy(base + ctx.edi + 0x6b, &refresh, 1);
    }
}

void MinorityShoulderAnimationBegin(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled() || animation_query.base) return;
    uint32_t hero = 0, body = 0, query = 0, count = 0, flags = 0, mask = 0;
    float speed = 0, angle = 0;
    MoveVector heading{};
    if (!ReadMove(base, ctx.esp, hero) || hero != ctx.ebx ||
        !MoveField(base, hero, 0x130, body) || !MovementOwner(base, hero, ctx.edi, body, heading) ||
        !MoveField(base, ctx.edi, 0x4c, speed) || !std::isfinite(speed) || speed < 0.f ||
        !MoveField(base, ctx.edi, 0x38, angle) || !std::isfinite(angle) || std::abs(angle) > 180.01f ||
        !MoveField(base, ctx.esp, 8, query) || !ReadMove(base, query, count) || count > 32 ||
        !MoveField(base, query, 0x88, flags) ||
        !MoveField(base, query, 0x90, mask) || (mask & 0x15) != 0x15) return;
    bool idle_fallback = false;
    if (speed <= .01f) {
        uint32_t slots=0,tree=0,owner=0,clip=0,bones=0,controller=0,control_flags=0;float pace=0;
        idle_fallback = speed==0.f && (flags&1) &&
            MoveField(base,hero,0x13c,controller)&&MoveField(base,controller,4,control_flags)&&(control_flags&0x40000)&&
            MoveField(base,hero,0xa0,slots)&&ReadMove(base,slots,tree)&&MoveField(base,tree,8,owner)&&owner==hero&&
            MoveField(base,tree,0x48,clip)&&MoveField(base,clip,0x14,bones)&&bones==64&&DirectionalGait(base,tree,pace);
        if(!idle_fallback)return;
    }
    // Native110525 already sets query bit0 for an armed actor. Retain that
    // authored query, but observe its selected row so the private armed gait
    // reaches the same playback/cache path as the unarmed shoulder variant.
    if((flags&1)&&!idle_fallback){
        uint32_t owned_body=0,owned_state=0;bool armed=false;
        if((!(DirectionalRequested(base,hero,owned_body,owned_state,armed)&&armed)&&
            !CrouchRequested(base,hero,owned_body,owned_state))||
           owned_body!=body||owned_state!=ctx.edi)return;
    }
    const bool run = RunRequested(base, hero, body, ctx.edi);
    animation_query = {base, ctx.esp, query, hero, body, ctx.edi, flags, 0, false, run, idle_fallback};
    if (run) { forward_run.tree = forward_run.clip = forward_run.row = 0; }

}

bool MinorityShoulderAnimationSelect(X86Context& ctx, uint8_t* base) {
    auto& scope = animation_query;
    if (scope.base != base || scope.changed || scope.run || ctx.esp < 0x1000) return false;
    uint32_t query = 0, body = 0, hero = 0, parent_return = 0;
    std::array<uint8_t, 0x1000> scratch_check{};
    if (!ReadMove(base, ctx.esp, query) || query != scope.query ||
        !MoveField(base, ctx.esp, 8, body) || body != scope.body ||
        !MoveField(base, ctx.esp, 12, parent_return) || parent_return != 0x1085bc ||
        !MoveField(base, ctx.esp, 16, hero) || hero != scope.hero ||
        !ReadMove(base, ctx.esp - 0x1000, scratch_check)) return false;
    const uint32_t adapted_flags = (scope.flags & 1) ? scope.flags : scope.flags | 0x15u;
    std::memcpy(base + query + 0x88, &adapted_flags, sizeof(adapted_flags));
    X86Context call = ctx;
    call.esp -= 4;
    uint32_t saved_return = 0; std::memcpy(&saved_return, base + call.esp, 4);
    constexpr uint32_t marker = 0xffffffe8;
    std::memcpy(base + call.esp, &marker, 4);
    x86_icall(call, base, 0x105b30);
    if(scope.idle_fallback&&!call.eax&&call.esp==ctx.esp+8){
        uint32_t count=0,item=0,id=0,kind=0,value=0;
        if(ReadMove(base,query,count)&&count<=32)for(uint32_t i=0;i<count;++i){
            if(!MoveField(base,query,4+i*4,item)||!MoveField(base,item,4,id)||id!=0x55||
               !MoveField(base,item,8,kind)||kind||!MoveField(base,item,0x10,value)||value!=1)continue;
            // Nicki has no matching armed idle for property55=1; retry only a failed stop query.
            const uint32_t neutral=0;std::memcpy(base+item+0x10,&neutral,4);
            call=ctx;call.esp-=4;std::memcpy(base+call.esp,&marker,4);
            x86_icall(call,base,0x105b30);
            std::memcpy(base+item+0x10,&value,4);break;
        }
    }
    std::memcpy(base + ctx.esp - 4, &saved_return, 4);
    if (!call.eax || call.esp != ctx.esp + 8) {
        std::memcpy(base + query + 0x88, &scope.flags, 4);
        if((scope.flags&1)&&call.esp==ctx.esp+8){
            // An unchanged armed query has already executed its native scorer.
            // Preserve a missing row without a second query or facing fallback.
            ctx=call;return true;
        }
        MoveVector movement{}, previous{}, pending{}; float movement_angle = 0, facing_angle = 0;
        if (!(scope.flags & 1) && !call.eax && call.esp == ctx.esp + 8 &&
            !MinorityShoulderPendingHeading(base, scope.hero, pending.x, pending.z) &&
            MoveField(base, scope.state, 0x2c, movement) && MoveField(base, scope.state, 0x3c, previous) &&
            MoveField(base, scope.state, 0x38, movement_angle) && MoveField(base, scope.state, 0x48, facing_angle) &&
            std::isfinite(movement_angle) &&
            std::isfinite(movement.x) && std::isfinite(movement.y) && std::isfinite(movement.z)) {
            // Characters without a matching strafe clip keep native travel-facing walking.
            std::memcpy(base + scope.state + 0x3c, &movement, sizeof(movement));
            std::memcpy(base + scope.state + 0x48, &movement_angle, sizeof(movement_angle));
        }
        MovementTrace(4, false, scope.hero, call.eax, {});
        return false;
    }
    scope.changed = true;
    scope.row = call.eax;
    if (MovementTracing()) {
        uint16_t animation = 0; ReadMove(base, call.eax, animation);
        MovementTrace(4, true, scope.hero, call.eax, {}, {}, float(animation));
    }
    ctx = call;
    return true;
}

void MinorityShoulderAnimationEnd(X86Context& ctx, uint8_t* base) {
    auto& scope = animation_query;
    if (scope.base != base || ctx.esp != scope.stack + 24) return;
    uint32_t current = 0;
    if (scope.changed && MoveField(base, scope.query, 0x88, current))
        std::memcpy(base + scope.query + 0x88, &scope.flags, 4);
    if (scope.changed) {
        uint32_t handle = 0; float angle = 0; pc::ShoulderLook input{};
        if (MoveField(base, scope.hero, 0x134, handle) && DirectionalAngle(base, scope.row, angle) &&
            pc::ShoulderLookSnapshot(input))
            // Native angular score retains the current row with a 1/24 bonus: 7.5 degrees
            // beyond the midpoint between this title's 90-degree (crouch45) authored rows.
            directional_selection = {base, scope.hero, scope.body, scope.state, handle, scope.row,
                input.epoch, angle, (scope.flags & 8) ? 30.f : 52.5f};
        else directional_selection = {};
    } else directional_selection = {};
    if (scope.run && (ctx.eax & 0xff) && RunRequested(base, scope.hero, scope.body, scope.state)) {
        uint32_t slots = 0, tree = 0, clip = 0, row = 0; uint16_t animation = 0;
        if (MoveField(base, scope.hero, 0xa0, slots) && ReadMove(base, slots, tree) &&
            MoveField(base, tree, 0x48, clip) && clip && MoveField(base, scope.body, 0xf8, row) &&
            row && ReadMove(base, row, animation) && RunPlaybackMatches(base, scope.body, tree, row)) {
            forward_run.tree = tree; forward_run.clip = clip; forward_run.row = row;
            MovementTrace(4, true, scope.hero, row, {}, {}, float(animation));
        }
    }
    scope = {};
}

void MinorityShoulderUnarmedPlayback(X86Context& ctx,uint8_t* base) {
    const auto& scope=animation_query;uint32_t caller=0,slot=0,original=0,body=0,state=0,name_object=0,text=0,flags=0;
    char expected[40]{},actual[40]{};bool armed=false;
    const bool crouch=scope.base==base&&scope.changed&&!scope.run&&ctx.ecx==scope.hero&&
        CrouchRequested(base,scope.hero,body,state);
    if(scope.base!=base||!scope.changed||scope.run||ctx.ecx!=scope.hero||
       !ReadMove(base,ctx.esp,caller)||caller!=0x2ccf2||!MoveField(base,ctx.esp,4,slot)||slot||
       (!crouch&&!DirectionalRequested(base,scope.hero,body,state,armed))||body!=scope.body||state!=scope.state||
       !MoveField(base,scope.row,0xc,flags)||(flags&8)||!UnarmedPoseName(base,body,scope.row,expected)||!MoveField(base,ctx.esp,8,name_object)||
       !ReadMove(base,name_object,text)||!MoveField(base,text,4,actual)||!std::memchr(actual,0,sizeof(actual))||
       std::strcmp(expected,actual)||!MoveField(base,ctx.esp,12,original))return;
    const uint32_t variant=crouch?(TurnFamily(base,body)?shoulder_pose::CrouchClip(base,original,actual):0):
        shoulder_pose::Clip(base,original,actual,armed);
    if(variant){
        std::memcpy(base+ctx.esp+12,&variant,4);
        static thread_local unsigned traced=0;
        if(MovementTracing()&&traced++<64)LOGR("event=shoulder_pose stage=select hero=%08X original=%08X variant=%08X armed=%u name=%s",scope.hero,original,variant,unsigned(armed),actual);
    }
}
bool MinorityShoulderUnarmedPlaybackChanged(X86Context& ctx,uint8_t* base) {
    uint32_t hero=0,caller=0,slot=0,requested=0,tree=0,clip=0;
    if(turn_reload_stack&&ctx.esp+12==turn_reload_stack&&
       MoveField(base,ctx.esp,8,hero)&&MoveField(base,ctx.esp,12,caller)&&caller==0xffffffe4u&&
       MoveField(base,ctx.esp,16,slot)&&!slot&&MoveField(base,ctx.esp,24,requested)&&
       UnarmedPoseSlot(base,hero,tree,clip)&&tree==ctx.esi&&requested!=clip&&
       (shoulder_pose::TurnOwned(base,requested)||shoulder_pose::TurnOwned(base,clip)))return true;
    const bool changed=MoveField(base,ctx.esp,8,hero)&&MoveField(base,ctx.esp,12,caller)&&caller==0x2ccf2&&
        MoveField(base,ctx.esp,16,slot)&&!slot&&MoveField(base,ctx.esp,24,requested)&&
        UnarmedPoseSlot(base,hero,tree,clip)&&tree==ctx.esi&&requested!=clip&&
        (shoulder_pose::Owned(base,requested)||shoulder_pose::Owned(base,clip)||shoulder_pose::TurnOwned(base,clip)||
         shoulder_pose::CrouchOwned(base,requested)||shoulder_pose::CrouchOwned(base,clip));
    static thread_local unsigned traced=0;
    if(changed&&MovementTracing()&&traced++<64)LOGR("event=shoulder_pose stage=reload hero=%08X previous=%08X requested=%08X derived=%u",hero,clip,requested,unsigned(shoulder_pose::Owned(base,requested)));
    return changed;
}
bool MinorityShoulderUnarmedPlaybackRequired(X86Context& ctx,uint8_t* base) {
    uint32_t hero=0,slot=0,body=0,state=0,tree=0,clip=0,selected=0,row=0,flags=0;char name[40]{};
    if(!MoveField(base,ctx.esp,0x34,hero)||!MoveField(base,ctx.esp,0x38,slot)||slot||
       !MoveField(base,hero,0x130,body)||body!=ctx.esi||!MoveField(base,body,0x100,selected)||selected!=ctx.ebp||
       !MoveField(base,ctx.esp,0x14,row)||!UnarmedPoseName(base,body,row,name)||
       !UnarmedPoseSlot(base,hero,tree,clip))return false;
    // Scripted same-ID playback can skip2B9C0 before the pointer-change guard.
    if(shoulder_pose::TurnOwned(base,clip)&&MoveField(base,row,0xc,flags)&&(flags&8))return true;
    const auto& scope=animation_query;bool armed=false;
    const bool crouch=CrouchRequested(base,hero,body,state);
    const bool wanted=scope.base==base&&scope.changed&&!scope.run&&scope.hero==hero&&scope.body==body&&scope.row==row&&
        MoveField(base,row,0xc,flags)&&!(flags&8)&&
        (crouch||DirectionalRequested(base,hero,body,state,armed))&&state==scope.state;
    if(shoulder_pose::CrouchOwned(base,clip))return !wanted||!crouch;
    if(shoulder_pose::Owned(base,clip))return !wanted||!shoulder_pose::Matches(base,clip,armed);
    // The PAS selection already succeeded. Validate the current same-name clip
    // before bypassing its cache, so unsupported rigs/allocation failure stay native.
    return wanted&&(crouch?(TurnFamily(base,body)&&shoulder_pose::CrouchClip(base,clip,name)!=0):
        shoulder_pose::Clip(base,clip,name,armed)!=0);
}

void MinorityShoulderDirectionalClock(X86Context& ctx, uint8_t* base) {
    uint32_t caller = 0, hero = 0, body = 0, state = 0, tree = 0, node = 0;
    float pace = 0, dt = 0; MoveVector travel{};
    if (!ReadMove(base, ctx.esp, caller) || (caller != 0x130dd5 && caller != 0x130df6)) return;
    const uint32_t offset = caller == 0x130dd5 ? 0x50 : 0x98;
    if (ctx.ecx < offset || !MoveField(base, ctx.ecx - offset, 8, hero) ||
        !DirectionalMotion(base, hero, body, state, tree, node, travel, pace) || tree != ctx.ecx - offset ||
        !MoveField(base, ctx.esp, 4, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !std::isfinite(X87_ST(0)) || X87_ST(0) <= 0 || X87_ST(0) > .25) return;
    //10F7E7 already multiplied dt by the native clip rate.10F7EA/10F7FB still
    // retain raw world dt, including for node fades and root velocity calculation.
    X87_ST(0) = x87_prec(ctx, X87_ST(0) * pace);
    MovementTrace(10, true, hero, state, travel, {}, pace);
}

void MinorityShoulderRunRootSingle(X86Context& ctx, uint8_t* base) {
    if (ctx.edi >= 0x50) {
        RunRootPose(ctx, base, ctx.edi - 0x50, 0x2e22d0);
        CarryRootPose(ctx, base, ctx.edi - 0x50, 0x2e22d0);
        JumpRootPose(ctx, base, ctx.edi - 0x50, 0x2e22d0);
        DirectionalRootPose(ctx, base, ctx.edi - 0x50, 0x2e22d0);
    }
}
void MinorityShoulderRunRootBlend(X86Context& ctx, uint8_t* base) {
    uint32_t tree = 0;
    if (MoveField(base, ctx.esp, 0x10, tree)) {
        RunRootPose(ctx, base, tree, 0x2e23a0);
        CarryRootPose(ctx, base, tree, 0x2e23a0);
        JumpRootPose(ctx, base, tree, 0x2e23a0);
        DirectionalRootPose(ctx, base, tree, 0x2e23a0);
    }
}
