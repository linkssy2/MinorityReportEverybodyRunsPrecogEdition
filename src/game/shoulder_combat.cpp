#include "../common/pc_controls.h"
#include "shoulder_lock.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>

bool MinorityShoulderHeading(uint8_t* base, uint32_t hero, float& x, float& z);

namespace {
struct Vec3 { float x, y, z; };
constexpr float kCone = 0.872664626f; // 50 degrees, within the existing native target query.
constexpr float kTurnRate = 3.141592654f; // Native quaternion half-angle rate: 360 yaw degrees/second.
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
template<class T> void Write(uint8_t* base, uint32_t address, const T& value) {
    std::memcpy(base + address, &value, sizeof(value));
}
bool Finite(Vec3 value) { return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z); }
bool Registered(uint8_t* base, uint32_t entity, uint32_t& handle) {
    uint32_t manager = 0, current = 0, generation = 0;
    if (!Field(base, entity, 0x134, handle) || !Read(base, 0x2db9f8, manager)) return false;
    const uint32_t slot = ((handle >> 3) & 0x3ff) * 8;
    return Field(base, manager, 0xa0 + slot, current) && current == entity &&
        Field(base, manager, 0xa4 + slot, generation) && generation == (handle >> 13);
}
bool Hero(uint8_t* base, uint32_t hero, uint32_t& controller, uint32_t& state, Vec3& heading) {
    uint32_t handle = 0, world = 0, local = 0, body = 0, index = 0, vtable = 0;
    uint32_t link = 0, parent = 0, flags = 0, action = 0, matrix = 0;
    if (!pc::ShoulderCameraEnabled() || !Read(base, 0x2dafe8, world) ||
        !Field(base, world, 0x110, local) || local != hero || !Registered(base, hero, handle) ||
        !Field(base, hero, 0xc, link) || (link && (!Field(base, link, 8, parent) || parent)) ||
        !Field(base, hero, 0x13c, controller) || !Field(base, controller, 4, flags) ||
        !Field(base, hero, 0x130, body) || !Field(base, body, 0x30, index) || (index != 0 && index != 0x15) ||
        !Field(base, body, 0xf8, action) || (action && (!Field(base, action, 0xc, flags) || (flags & 8))) ||
        !Field(base, hero, 0x54, matrix) || matrix != hero + 0x14 ||
        !Field(base, body, 0x34 + index * 4, state) || !Read(base, state, vtable) ||
        vtable != (index ? 0x28cdfcu : 0x28cc8cu)) return false;
    heading.y = 0;
    return MinorityShoulderHeading(base, hero, heading.x, heading.z) && Finite(heading) &&
        std::abs(std::hypot(heading.x, heading.z) - 1.0f) < .001f;
}
bool Forward(uint8_t* base, uint32_t hero, Vec3& value) {
    uint32_t transform = 0;
    return Field(base, hero, 0x54, transform) && Field(base, transform, 0x20, value) && Finite(value) &&
        std::hypot(value.x, value.z) > .0001f;
}
bool OrdinaryIntent(uint8_t* base, uint32_t state) {
    uint32_t input = 0, held = 0, pressed = 0, vtable = 0, index = 0, attack = 0;
    if (!Read(base, 0x2dc084, input) || !Field(base, input, 0xfc, held) || !Field(base, input, 0x100, pressed)) return false;
    const uint32_t actions = held | pressed;
    if (actions & 0xc) return false; // Projectile and grapple keep their native targeting.
    if (actions & 0x30) return true;
    return Read(base, state, vtable) && vtable == 0x28cdfc && Field(base, state, 0x90, index) && index < 4 &&
        Field(base, state, 0x3c + index * 4, attack) && attack >= 1 && attack <= 6;
}
bool TargetInReach(uint8_t* base, uint32_t hero, uint32_t handle) {
    uint32_t manager = 0, target = 0, generation = 0, actual = 0, hero_transform = 0, target_transform = 0;
    Vec3 a{}, b{};
    const uint32_t slot = ((handle >> 3) & 0x3ff) * 8;
    if (!handle || !Read(base, 0x2db9f8, manager) || !Field(base, manager, 0xa0 + slot, target) || target == hero ||
        !Field(base, manager, 0xa4 + slot, generation) || generation != (handle >> 13) ||
        !Field(base, target, 0x134, actual) || actual != handle ||
        !Field(base, hero, 0x54, hero_transform) || !Field(base, target, 0x54, target_transform) ||
        !Field(base, hero_transform, 0x30, a) || !Field(base, target_transform, 0x30, b) || !Finite(a) || !Finite(b)) return false;
    const double x = double(b.x) - a.x, y = double(b.y) - a.y, z = double(b.z) - a.z;
    const double distance = std::hypot(x, z);
    return distance > .0001 && x*x + y*y + z*z <= 16.0;
}
bool Trace(uint8_t* base, unsigned kind = 0) {
    static const bool enabled = [] { const char* value = diag::Environment("MR_CAMERA_TRACE"); return value && !std::strcmp(value, "1"); }();
    static thread_local std::array<unsigned, 4> rows{};
    static thread_local std::array<uint32_t, 4> last{};
    uint32_t now = 0;
    if (!enabled || kind >= rows.size() || !Read(base, 0x2f0360, now) || uint32_t(now - last[kind]) < 500 || rows[kind] >= 180) return false;
    last[kind] = now;
    return rows[kind]++ < 180;
}
struct TurnSample { uint8_t* base = nullptr; uint32_t stack = 0, hero = 0; Vec3 before{}; float dt = 0; };
thread_local TurnSample turn;

// Commands are destroyed by 12DAB0 at the end of every body update. Keep values,
// never a borrowed command or list link, while native locomotion turns the hero.
struct AttackValues {
    uint32_t priority = 0, target = 0, attack = 0;
    Vec3 direction{};
    std::array<uint8_t, 4> flags{};
    uint32_t extra = 0;
};
static_assert(sizeof(AttackValues) == 0x20);
struct PendingAttack {
    uint8_t* base = nullptr;
    uint32_t world = 0, hero = 0, handle = 0, body = 0, state = 0, started = 0;
    uint64_t epoch = 0;
    AttackValues values{};
};
thread_local PendingAttack pending;
thread_local bool wait_for_release = false;

bool Actions(uint8_t* base, uint32_t& actions) {
    uint32_t input = 0, held = 0, pressed = 0;
    if (!Read(base, 0x2dc084, input) || !Field(base, input, 0xfc, held) || !Field(base, input, 0x100, pressed)) return false;
    actions = held | pressed;
    if (!(actions & 0x30)) wait_for_release = false;
    return true;
}
bool PreparationOwner(uint8_t* base, uint32_t hero, uint32_t& body, uint32_t& state,
                      uint32_t& world, uint32_t& handle, uint32_t& now, uint64_t& epoch, Vec3& heading) {
    uint32_t controller = 0, vtable = 0, action = 0, flags = 0, matrix = 0, actions = 0;
    pc::ShoulderLook look{};
    if (!Hero(base, hero, controller, state, heading) || !Read(base, state, vtable) || vtable != 0x28cc8c ||
        !Field(base, hero, 0x130, body) || !Field(base, body, 0x130, flags) || (flags & 0x1000200) ||
        !Field(base, body, 0xf8, action) || (action && (!Field(base, action, 0xc, flags) || (flags & 8))) ||
        !Field(base, hero, 0x54, matrix) || matrix != hero + 0x14 ||
        !Read(base, 0x2dafe8, world) || !Registered(base, hero, handle) || !Read(base, 0x2f0360, now) ||
        !Actions(base, actions) || (actions & 0xc) || !pc::ShoulderLookSnapshot(look)) return false;
    epoch = look.epoch;
    return true;
}
bool OrdinaryValues(uint8_t* base, uint32_t command, AttackValues& values) {
    uint32_t vtable = 0, type = 0;
    return Read(base, command, vtable) && vtable == 0x287500 && Field(base, command, 0xc, type) && type == 0x15 &&
        Field(base, command, 0x10, values) && Finite(values.direction) &&
        (values.attack == 1 || values.attack == 3 || values.attack == 4 || values.attack == 6);
}
bool PreparationQueue(uint8_t* base, uint32_t body, uint32_t& ordinary) {
    uint32_t node = 0, previous = body;
    ordinary = 0;
    if (!Read(base, body, node)) return false;
    for (unsigned i = 0; i < 64; ++i) {
        uint32_t back = 0, type = 0, next = 0;
        if (node == body + 4) return Field(base, body, 8, back) && back == previous;
        if (node < 4 || !Field(base, node, 4, back) || back != previous || !Field(base, node, 8, type) ||
            !Read(base, node, next)) return false;
        if (type == 0x15) {
            AttackValues values{};
            if (!OrdinaryValues(base, node - 4, values)) {
                if (Trace(base, 3)) LOGR("CAMERA event=shoulder_melee_cancel reason=nonordinary_command body=%08X type=%u", body, type);
                return false;
            }
            if (!ordinary) ordinary = node - 4;
        } else if (type != 0) {
            if (Trace(base, 3)) LOGR("CAMERA event=shoulder_melee_cancel reason=competing_command body=%08X type=%u", body, type);
            return false; // Reactions, grapple, projectile and scripted requests supersede preparation.
        }
        previous = node; node = next;
    }
    return false;
}
Vec3 StrikeDirection(uint8_t* base, uint32_t hero, AttackValues& values, Vec3 heading) {
    uint32_t locked=0;
    const bool selected=MinorityShoulderLockTarget(base,hero,locked);
    if (selected) MinorityShoulderLockHeading(base,hero,heading.x,heading.z);
    if (selected && TargetInReach(base, hero, locked)) {
        values.target=locked;
        uint32_t manager = 0, target = 0, transform = 0;
        Vec3 a{}, b{};
        Read(base, 0x2db9f8, manager);
        Field(base, manager, 0xa0 + ((values.target >> 3) & 0x3ff) * 8, target);
        Field(base, hero, 0x54, transform); Field(base, transform, 0x30, a);
        Field(base, target, 0x54, transform); Field(base, transform, 0x30, b);
        const float length = std::hypot(b.x-a.x, b.z-a.z);
        values.direction = {(b.x-a.x)/length, 0, (b.z-a.z)/length};
    } else { values.target = 0; values.direction = heading; }
    return values.direction;
}
bool Aligned(uint8_t* base, uint32_t hero, Vec3 desired) {
    Vec3 forward{};
    if (!Forward(base, hero, forward)) return false;
    return (double(forward.x)*desired.x + double(forward.z)*desired.z) /
        std::hypot(double(forward.x), double(forward.z)) >= std::cos(0.3490658503988659); // 20 degrees.
}
bool PendingCurrent(uint8_t* base, Vec3& heading) {
    if (!pending.base) return false;
    uint32_t body = 0, state = 0, world = 0, handle = 0, now = 0;
    uint64_t epoch = 0;
    if (pending.base != base || !PreparationOwner(base, pending.hero, body, state, world, handle, now, epoch, heading) ||
        body != pending.body || state != pending.state || world != pending.world || handle != pending.handle || epoch != pending.epoch) {
        if (Trace(base, 3)) LOGR("CAMERA event=shoulder_melee_cancel reason=owner_or_input hero=%08X", pending.hero);
        pending = {}; return false;
    }
    if (uint32_t(now - pending.started) > 750) {
        uint32_t actions = 0; Actions(base, actions);
        wait_for_release = (actions & 0x30) != 0;
        if (Trace(base, 3)) LOGR("CAMERA event=shoulder_melee_cancel reason=deadline hero=%08X", pending.hero);
        pending = {}; return false;
    }
    StrikeDirection(base, pending.hero, pending.values, heading);
    return true;
}
bool Dispatch(const X86Context& ctx, uint8_t* base) {
    uint32_t pool = 0;
    std::array<uint8_t, 0x400> scratch{};
    if (ctx.esp < scratch.size() || !Read(base, ctx.esp - uint32_t(scratch.size()), scratch) ||
        !Read(base, 0x2e20d0, pool) || !pool) return false;
    const auto saved = pending;
    auto call = ctx;
    const uint32_t top = ctx.esp - 0x40;
    auto invoke = [&](uint32_t function, uint32_t receiver, std::initializer_list<uint32_t> args) {
        call = ctx; call.ecx = receiver; call.esp = top - uint32_t(4 * (args.size()+1));
        Write(base, call.esp, 0xfffffff0u);
        uint32_t offset = 4;
        for (uint32_t arg : args) { Write(base, call.esp+offset, arg); offset += 4; }
        x86_icall(call, base, function);
        return call.eax;
    };
    const uint32_t command = invoke(0xb49a0, pool, {0x30, 0});
    if (command) {
        const auto& v = saved.values;
        uint32_t x = 0, y = 0, z = 0;
        std::memcpy(&x, &v.direction.x, 4); std::memcpy(&y, &v.direction.y, 4); std::memcpy(&z, &v.direction.z, 4);
        invoke(0x55b30, command, {v.target, v.attack, x,y,z, v.flags[0],v.flags[1],v.flags[2],v.flags[3], v.extra,v.priority});
        invoke(0x106e50, saved.body, {command});
        pending = {};
    }
    Write(base, ctx.esp - uint32_t(scratch.size()), scratch);
    return command != 0;
}
} // namespace

bool MinorityShoulderPendingHeading(uint8_t* base, uint32_t hero, float& x, float& z) {
    if (!pending.base || pending.hero != hero) return false;
    Vec3 heading{};
    uint32_t command = 0;
    if (!PendingCurrent(base, heading) || !PreparationQueue(base, pending.body, command)) { pending = {}; return false; }
    x = pending.values.direction.x; z = pending.values.direction.z;
    return true;
}

void MinorityShoulderMeleePrepare(X86Context& ctx, uint8_t* base) {
    if (!pending.base && !wait_for_release) return;
    uint32_t hero = 0, world = 0, local = 0, actions = 0;
    if (!Field(base, ctx.esp, 0x2c, hero) || !Read(base, 0x2dafe8, world) || !Field(base, world, 0x110, local)) {
        pending = {}; return;
    }
    if (hero != local && (!pending.base || hero != pending.hero)) return; // Other actors share this routine.
    Actions(base, actions);
    if (!pending.base) return;
    Vec3 heading{};
    uint32_t command = 0;
    if (!PendingCurrent(base, heading) || ctx.eax != pending.body || !PreparationQueue(base, pending.body, command)) {
        pending = {}; return;
    }
    if (command) return; // The fresh native command is checked at the transition seam; never enqueue a duplicate.
    if (Aligned(base, pending.hero, pending.values.direction)) {
        if (Trace(base, 2)) LOGR("CAMERA event=shoulder_melee_prepared hero=%08X attack=%u age_limit_ms=750", pending.hero, pending.values.attack);
        Dispatch(ctx, base);
    }
}

bool MinorityShoulderMeleeDefer(X86Context& ctx, uint8_t* base) {
    if (ctx.edx != 0x15) return false;
    uint32_t hero = 0, body = 0, state = 0, world = 0, handle = 0, now = 0, command = 0;
    uint64_t epoch = 0;
    Vec3 heading{};
    if (!Field(base, ctx.esp, 0x10, hero) || !PreparationOwner(base, hero, body, state, world, handle, now, epoch, heading) ||
        body != ctx.esi || state != ctx.ebp || !PreparationQueue(base, body, command) || !command) return false;
    uint32_t actions = 0;
    if (!Actions(base, actions) || (!pending.base && !wait_for_release && !(actions & 0x30))) return false;
    AttackValues values{};
    if (!OrdinaryValues(base, command, values)) return false;
    StrikeDirection(base, hero, values, heading);
    Vec3 current{};
    const bool valid = PendingCurrent(base, current);
    if (wait_for_release) return true;
    if (Aligned(base, hero, values.direction)) {
        Write(base, command + 0x14, values.target); Write(base, command + 0x1c, values.direction);
        pending = {}; return false;
    }
    if (!valid) pending = {base, world, hero, handle, body, state, now, epoch, values};
    else pending.values = values; // Keep the original deadline even if the button is held.
    if (Trace(base, 2)) LOGR("CAMERA event=shoulder_melee_prepare hero=%08X attack=%u target=%08X alignment_degrees=20", hero, values.attack, values.target);
    return true;
}

void MinorityShoulderMeleeAim(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, controller = 0, state = 0;
    Vec3 heading{}, old{};
    if (!Read(base, ctx.esp, hero) || !Hero(base, hero, controller, state, heading) || controller != ctx.ecx ||
        !OrdinaryIntent(base, state) || !Field(base, ctx.esp, 0x18, old) || !Finite(old)) return;
    MinorityShoulderLockHeading(base,hero,heading.x,heading.z);
    Write(base, ctx.esp + 0x18, heading);
}

void MinorityShoulderMeleeCone(X86Context& ctx, uint8_t* base) {
    uint32_t caller = 0, controller = 0, state = 0;
    Vec3 heading{};
    float cone = 0;
    if (MinorityShoulderLockQuery(base)) return;
    if (!Field(base, ctx.esp, 0x6c, caller) || caller != 0x5a92f ||
        !Hero(base, ctx.ebp, controller, state, heading) || !OrdinaryIntent(base, state) ||
        !Field(base, ctx.esp, 0x24, cone) || !std::isfinite(cone) || cone <= 0) return;
    Write(base, ctx.esp + 0x24, std::min(cone, kCone));
}

void MinorityShoulderMeleeCommand(X86Context& ctx, uint8_t* base) {
    uint32_t caller = 0, hero = 0, controller = 0, state = 0, target = 0, attack = 0, vtable = 0;
    Vec3 heading{}, direction{};
    if (!Read(base, ctx.esp, caller)) return;
    uint32_t expected_controller = 0;
    switch (caller) {
    case 0x54e54: case 0x54ec3: case 0x54f29: case 0x54f8d:
        hero = ctx.ebx; expected_controller = ctx.ebp; break;
    case 0x5ac30:
        if (!Field(base, ctx.esp, 0x4c, hero)) return;
        expected_controller = ctx.edi; break;
    default: return;
    }
    if (!Hero(base, hero, controller, state, heading) || controller != expected_controller ||
        !Read(base, ctx.eax, vtable) || vtable != 0x287500 ||
        !Field(base, ctx.eax, 0x18, attack) || (attack != 1 && attack != 3 && attack != 4 && attack != 6) ||
        !Field(base, ctx.eax, 0x14, target) || !Field(base, ctx.eax, 0x1c, direction)) return;
    uint32_t locked=0;
    const bool selected=MinorityShoulderLockTarget(base,hero,locked);
    if(selected) MinorityShoulderLockHeading(base,hero,heading.x,heading.z);
    const uint32_t accepted = selected && TargetInReach(base, hero, locked) ? locked : 0;
    Write(base, ctx.eax + 0x14, accepted);
    Write(base, ctx.eax + 0x1c, heading);
    if (Trace(base)) LOGR("CAMERA event=shoulder_melee_command hero=%08X target_before=%08X target_after=%08X attack=%u manual_lock=%u", hero, target, accepted, attack,unsigned(selected));
}

void MinorityShoulderMeleeTurn(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, controller = 0, state = 0, caller = 0, vtable = 0, index = 0, attack = 0, info = 0, direction = 0;
    float dt = 0, rate = 0;
    Vec3 heading{}, desired{}, before{};
    if (!Read(base, ctx.esp, hero) || !Field(base, ctx.esp, 0x24, caller) || caller != 0x116139 ||
        !Hero(base, hero, controller, state, heading) || !Read(base, state, vtable) || vtable != 0x28cdfc ||
        !Field(base, state, 0x90, index) || index > 3 || !Field(base, state, 0x3c + 4*index, attack) || attack < 1 || attack > 6 ||
        !Field(base, ctx.esp, 4, direction) || !Read(base, direction, desired) || !Finite(desired) || std::hypot(desired.x, desired.z) < .0001f ||
        !Field(base, ctx.esp, 8, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f ||
        !Field(base, ctx.esp, 0xc, rate) || !std::isfinite(rate)) return;
    if (rate == -1 && (!Field(base, hero, 0x140, info) || !Field(base, info, 0x3c, rate))) return;
    if (!std::isfinite(rate) || rate <= 0) return;
    Write(base, ctx.esp + 0xc, std::min(rate, kTurnRate));
    if (!turn.base && Trace(base, 1) && Forward(base, hero, before)) turn = {base, ctx.esp + 16, hero, before, dt};
}

void MinorityShoulderMeleeTurnDone(X86Context& ctx, uint8_t* base) {
    if (turn.base != base || turn.stack != ctx.esp) return;
    Vec3 after{};
    if (Forward(base, turn.hero, after)) {
        const double cross = double(turn.before.z) * after.x - double(turn.before.x) * after.z;
        const double dot = double(turn.before.x) * after.x + double(turn.before.z) * after.z;
        LOGR("CAMERA event=shoulder_melee_turn hero=%08X yaw_step_radians=%.6f dt=%.6f limit_yaw_degrees_per_second=360", turn.hero, std::atan2(cross, dot), turn.dt);
    }
    turn = {};
}
