#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {
struct Vec3 { float x, y, z; };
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
bool Finite(Vec3 value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}
bool Owner(uint8_t* base, uint32_t camera, uint32_t& hero, uint32_t& world, uint32_t& handle,
           bool armed_selection = false) {
    uint32_t manager = 0, outer = 0, flow = 0, vtable = 0, state = 0;
    uint8_t render_flags = 0;
    if (!Read(base, 0x2df858, manager) || !Read(base, manager, outer) || outer != 3 ||
        !Field(base, manager, 0x10, flow) || !Read(base, flow, vtable) || vtable != 0x2896e4 ||
        !Field(base, flow, 0xc, state) || state != 3 ||
        !Field(base, flow, 0x16, render_flags) || (render_flags & 2)) return false;

    uint32_t chase = 0, game = 0, active = 0, game_world = 0;
    uint32_t world_camera = 0, target = 0, link = 0, parent = 0;
    uint32_t mode = 0, requested = 0, flags = 0, transition = 0;
    float letterbox = 0;
    return Read(base, camera, vtable) && vtable == 0x286f10 &&
        Read(base, 0x2dbd1c, chase) && camera == chase &&
        Read(base, 0x2dbc08, game) && Field(base, game, 0x50, active) && camera == active &&
        Read(base, 0x2dafe8, world) && Field(base, game, 0x40, game_world) && world == game_world &&
        Field(base, world, 0x114, world_camera) && camera == world_camera &&
        Field(base, world, 0x110, hero) && Field(base, hero, 0x134, handle) &&
        Field(base, camera, 0x174, target) && target == handle &&
        Field(base, camera, 0xc, link) && (!link || (Field(base, link, 8, parent) && !parent)) &&
        Field(base, camera, 0x330, requested) && requested == 6 &&
        Field(base, camera, 0x338, mode) && mode == (armed_selection ? 6u : 4u) &&
        Field(base, camera, 0x2cc, flags) && !(flags & 2) &&
        Read(base, 0x2dbe84, letterbox) && letterbox == 0.0f &&
        Field(base, camera, 0x22c, transition) && transition <= (armed_selection ? 2u : 1u);
}

constexpr float kRadius = 2.6f, kShoulder = .55f, kPitchLimit = 1.05f, kShoulderSeconds = .2f;
constexpr float kAimRadius = 1.8f, kAimWidth = .65f;
constexpr float kShoulderHeight = 1.05f;
struct Orbit {
    uint8_t* base = nullptr;
    uint32_t camera = 0, hero = 0, world = 0, handle = 0, stack = 0;
    uint64_t serial = 0, epoch = 0;
    float yaw = 0, pitch = 0;
    float shoulder = kShoulder, shoulder_start = kShoulder, shoulder_target = kShoulder;
    float shoulder_time = kShoulderSeconds;
    bool positioned = false, unavailable = false, published = false;
    float aim = 0;
    bool armed = false, aim_requested = false, aim_valid = false;
    Vec3 collision_anchor{};
    float collision_distance = 0;
    bool collision_valid = false;
    Vec3 collision_corrected{}, collision_desired{};
    Vec3 collision_requested{};
    bool collision_blocked=false, collision_holding=false;
    bool view_completed=false;
    bool close_camera=false;
    Vec3 close_anchor{};
    float close_yaw=0,close_pitch=0,body_opacity=1;
};
thread_local Orbit orbit;
thread_local float shoulder_selected_offset = kShoulder;
void TraceShoulderSwap();

bool Seed(uint8_t* base, uint32_t camera, uint32_t hero, uint32_t world, uint32_t handle, float shoulder_offset) {
    Vec3 forward{};
    if (!Field(base, camera, 0x34, forward) || !Finite(forward)) return false;
    const double horizontal = std::hypot(double(forward.x), double(forward.z));
    const double length = std::hypot(horizontal, double(forward.y));
    if (horizontal < .0001 || length < .5 || length > 2) return false;
    orbit = {base, camera, hero, world, handle, 0, 0, 0,
             float(std::atan2(forward.x, forward.z)),
             std::clamp(float(std::atan2(forward.y, horizontal)), -kPitchLimit, kPitchLimit)};
    orbit.shoulder = orbit.shoulder_start = orbit.shoulder_target = shoulder_offset;
    return true;
}

bool Prepare(uint8_t* base, uint32_t camera, uint32_t expected_hero, pc::ShoulderLook& input) {
    uint32_t hero = 0, world = 0, handle = 0;
    if (!pc::ShoulderCameraEnabled() || !Owner(base, camera, hero, world, handle)) { orbit = {}; return false; }
    // Shared native movement callbacks also visit NPCs; their queries must not reset the player's orbit.
    if (expected_hero && hero != expected_hero) return false;
    const bool available = pc::ShoulderLookSnapshot(input);
    if (!available) input = {};
    if (!std::isfinite(input.mouse_yaw) || !std::isfinite(input.mouse_pitch) ||
        !std::isfinite(input.stick_x) || !std::isfinite(input.stick_y) ||
        std::abs(input.stick_x) > 1 || std::abs(input.stick_y) > 1) return false;
    if (available) shoulder_selected_offset = input.centered_shoulder ? 0.f : input.left_shoulder ? -kShoulder : kShoulder;
    const bool identity = orbit.base == base && orbit.camera == camera && orbit.hero == hero &&
                          orbit.world == world && orbit.handle == handle;
    // Re-enter at the current view after focus, menu, toggle or camera ownership changes.
    const bool gap = available && orbit.serial &&
        (input.epoch != orbit.epoch || input.serial < orbit.serial ||
         input.serial - orbit.serial > 4 || orbit.unavailable);
    if ((!identity || gap) && !Seed(base, camera, hero, world, handle, shoulder_selected_offset)) { orbit = {}; return false; }
    orbit.unavailable = !available;
    uint32_t controller = 0, flags = 0;
    orbit.armed = Field(base, hero, 0x13c, controller) && Field(base, controller, 4, flags) && (flags & 0x40000);
    orbit.aim_requested = available && input.aim_held && orbit.armed;
    const float shoulder_target = shoulder_selected_offset;
    if (available && shoulder_target != orbit.shoulder_target) {
        orbit.shoulder_start = orbit.shoulder;
        orbit.shoulder_target = shoulder_target;
        orbit.shoulder_time = 0;
        TraceShoulderSwap();
    }
    if (available && input.serial != orbit.serial) {
        const float sensitivity = 1.f - (1.f - kAimWidth) * orbit.aim;
        orbit.yaw = float(std::remainder(double(orbit.yaw) + input.mouse_yaw * sensitivity, 6.283185307179586));
        orbit.pitch = std::clamp(orbit.pitch + input.mouse_pitch * sensitivity, -kPitchLimit, kPitchLimit);
        orbit.serial = input.serial;
        orbit.epoch = input.epoch;
    }
    return true;
}

Vec3 Direction() {
    const float horizontal = std::cos(orbit.pitch);
    return {std::sin(orbit.yaw) * horizontal, std::sin(orbit.pitch), std::cos(orbit.yaw) * horizontal};
}

struct LookRestore {
    uint8_t* base = nullptr;
    uint32_t camera = 0, stack = 0;
    Vec3 target{};
};
thread_local LookRestore restore;
bool TraceEnabled() {
    static const bool enabled = [] {
        const char* value = diag::Environment("MR_CAMERA_TRACE");
        return value && std::strcmp(value, "1") == 0;
    }();
    return enabled;
}
bool Trace(std::atomic<unsigned>& rows) {
    if (!TraceEnabled()) return false;
    const unsigned call = rows.fetch_add(1, std::memory_order_relaxed);
    return call < 3 || (call < 15360 && call % 120 == 0);
}
void TraceShoulderSwap() {
    static std::atomic<unsigned> rows{0};
    if (TraceEnabled() && rows.fetch_add(1, std::memory_order_relaxed) < 64)
        LOGR("CAMERA event=shoulder_swap side=%s offset=%.3f yaw=%.5f pitch=%.5f duration=0.20",
             shoulder_selected_offset==0?"center":shoulder_selected_offset<0?"left":"right",orbit.shoulder,orbit.yaw,orbit.pitch);
}
}  // namespace

bool MinorityShoulderArmedCamera(X86Context& ctx, uint8_t* base) {
    uint32_t camera = 0, hero = 0, world = 0, handle = 0, armed_mode = 0, controller = 0, flags = 0;
    // Only the automatic armed-camera branch; native mode4 retains collision and view ownership.
    return pc::ShoulderCameraEnabled() && Field(base, ctx.esp, 0x10, camera) && camera == ctx.eax &&
        Owner(base, camera, hero, world, handle, true) && Field(base, camera, 0x33c, armed_mode) && armed_mode == 8 &&
        Field(base, hero, 0x13c, controller) && Field(base, controller, 4, flags) && (flags & 0x2040000) == 0x2040000;
}

bool MinorityShoulderGameplayOwner(uint8_t* base, uint32_t expected_hero) {
    uint32_t camera = 0, hero = 0, world = 0, handle = 0;
    return pc::ShoulderCameraEnabled() && expected_hero && Read(base, 0x2dbd1c, camera) &&
        Owner(base, camera, hero, world, handle) && hero == expected_hero;
}

float MinorityShoulderAimScale(uint8_t* base, uint32_t camera) {
    uint32_t hero = 0, world = 0, handle = 0;
    if (!pc::ShoulderCameraEnabled() || orbit.base != base || orbit.camera != camera ||
        orbit.unavailable || !orbit.aim_valid || !Owner(base, camera, hero, world, handle) ||
        hero != orbit.hero || world != orbit.world || handle != orbit.handle) return 1.f;
    return 1.f - (1.f - kAimWidth) * orbit.aim;
}

bool MinorityShoulderHeading(uint8_t* base, uint32_t hero, float& x, float& z) {
    if (!pc::ShoulderCameraEnabled()) { orbit = {}; return false; }
    uint32_t camera = 0;
    pc::ShoulderLook input{};
    if (!hero || !Read(base, 0x2dbd1c, camera) || !Prepare(base, camera, hero, input)) return false;
    x = std::sin(orbit.yaw); z = std::cos(orbit.yaw);
    return true;
}

bool MinorityShoulderView(uint8_t* base, uint32_t hero, float& px, float& py, float& pz,
                          float& dx, float& dy, float& dz) {
    uint32_t camera = 0;
    pc::ShoulderLook input{};
    Vec3 position{};
    if (!hero || !Read(base, 0x2dbd1c, camera) || !Prepare(base, camera, hero, input) ||
        !Field(base, camera, 0x44, position) || !Finite(position)) return false;
    const Vec3 direction = Direction();
    px = position.x; py = position.y; pz = position.z;
    dx = direction.x; dy = direction.y; dz = direction.z;
    return true;
}

void MinorityShoulderPosition(X86Context& ctx, uint8_t* base) {
    orbit.view_completed = false;
    orbit.positioned = false;
    orbit.published = false;
    orbit.aim_valid = false;
    if (!pc::ShoulderCameraEnabled()) { orbit = {}; return; }
    uint32_t camera = 0;
    Vec3 candidate{}, center{};
    float dt = 0, height = 0;
    pc::ShoulderLook input{};
    if (!Field(base, ctx.esp, 0xc, camera) || !Prepare(base, camera, 0, input) ||
        !Field(base, ctx.esp, 0x10, candidate) || !Finite(candidate) ||
        !Field(base, ctx.esp, 0xbc, center.x) || !Field(base, ctx.esp, 0xb8, center.y) ||
        !Field(base, ctx.esp, 0xb4, center.z) || !Finite(center) ||
        !Field(base, ctx.esp, 0x50, height) || !std::isfinite(height) ||
        !Field(base, ctx.esp, 0x11c, dt) || !std::isfinite(dt) || dt <= 0 || dt > .1f) {
        orbit.collision_valid = false;
        return;
    }
    orbit.aim += ((orbit.aim_requested ? 1.f : 0.f) - orbit.aim) * (1.f - std::exp(-dt / .075f));
    if (orbit.aim < .0001f) orbit.aim = 0;
    if (orbit.aim > .9999f) orbit.aim = 1;
    const float sensitivity = 1.f - (1.f - kAimWidth) * orbit.aim;
    orbit.yaw = float(std::remainder(double(orbit.yaw) + input.stick_x * 2.8f * dt * sensitivity, 6.283185307179586));
    orbit.pitch = std::clamp(orbit.pitch + input.stick_y * 2.0f * dt * sensitivity, -kPitchLimit, kPitchLimit);
    orbit.shoulder_time = std::min(orbit.shoulder_time + dt, kShoulderSeconds);
    const float t = orbit.shoulder_time / kShoulderSeconds;
    const float eased = t * t * (3.f - 2.f * t);
    orbit.shoulder = orbit.shoulder_start + (orbit.shoulder_target - orbit.shoulder_start) * eased;
    const Vec3 forward = Direction();
    float radius = kRadius + (kAimRadius - kRadius) * orbit.aim;
    center.y += kShoulderHeight - height;
    height = kShoulderHeight;
    const bool was_close=orbit.close_camera;
    if(orbit.close_camera && (std::hypot(center.x-orbit.close_anchor.x,center.y-orbit.close_anchor.y,
        center.z-orbit.close_anchor.z)>.5f || std::abs(std::remainder(orbit.yaw-orbit.close_yaw,6.2831853f))>.5f ||
        std::abs(orbit.pitch-orbit.close_pitch)>.35f)) orbit.close_camera=false;
    if(!was_close && orbit.collision_valid && orbit.collision_blocked && orbit.collision_distance<1.6f) {
        orbit.close_camera=true;orbit.close_anchor=center;orbit.close_yaw=orbit.yaw;orbit.close_pitch=orbit.pitch;
    }
    if(orbit.close_camera)radius=std::min(radius,.85f);
    const float side=orbit.close_camera?orbit.shoulder*(.12f/kShoulder):orbit.shoulder;
    candidate = {center.x - forward.x * radius + std::cos(orbit.yaw) * side,
                 center.y - forward.y * radius,
                 center.z - forward.z * radius - std::sin(orbit.yaw) * side};
    // Recover distance gradually after a wall retracts the camera. Apply this on
    // the current orbit ray BEFORE both native solvers, never to their output.
    // World-position averaging would lag turns and can cross intervening walls.
    const Vec3 boom{candidate.x-center.x,candidate.y-center.y,candidate.z-center.z};
    const float distance = std::hypot(boom.x,boom.y,boom.z);
    const auto unchanged=[](Vec3 a,Vec3 b) {
        return std::abs(a.x-b.x)<.00001f && std::abs(a.y-b.y)<.00001f && std::abs(a.z-b.z)<.00001f;
    };
    const Vec3 desired=candidate;
    orbit.collision_holding=false;
    if (orbit.collision_valid && orbit.collision_blocked && unchanged(center,orbit.collision_anchor) &&
        unchanged(desired,orbit.collision_desired)) {
        // A corner may deflect sideways as well as shorten the boom. Reducing
        // that solution to a distance and projecting it onto the original ray
        // creates a new collision request even when the player is idle.
        // Revalidate the complete previous solution through both wall solvers.
        candidate=orbit.collision_corrected;
        orbit.collision_holding=true;
    } else if (orbit.collision_valid && distance > .0001f) {
        const float recovered = orbit.collision_distance +
            (distance-orbit.collision_distance)*(1.f-std::exp(-dt/.22f));
        const float scale = std::clamp(recovered/distance,0.f,1.f);
        candidate = {center.x+boom.x*scale,center.y+boom.y*scale,center.z+boom.z*scale};
    }
    orbit.collision_anchor = center;
    orbit.collision_desired = desired;
    orbit.collision_requested = candidate;
    if (!Finite(candidate) || !std::isfinite(height)) return;
    // Both original wall solvers consume this candidate; never move it after collision.
    std::memcpy(base + ctx.esp + 0x10, &candidate, sizeof(candidate));
    // Current and previous native sweep anchors must rise with the shoulder view.
    std::memcpy(base + ctx.esp + 0xb8, &center.y, sizeof(center.y));
    std::memcpy(base + ctx.esp + 0x50, &height, sizeof(height));
    orbit.stack = ctx.esp; orbit.positioned = true;
    static std::atomic<unsigned> rows{0};
    if (Trace(rows))
        LOGR("CAMERA event=shoulder_orbit camera=%08X hero=%08X yaw=%.5f pitch=%.5f shoulder=%.3f armed=%u aim=%.3f radius=%.3f target=%08X input_serial=%llu collision=native_next samples=bounded", camera, orbit.hero, orbit.yaw, orbit.pitch, orbit.shoulder, unsigned(orbit.armed), orbit.aim, radius, ctx.edi, static_cast<unsigned long long>(orbit.serial));
}

bool MinorityShoulderCollisionTransition(X86Context& ctx, uint8_t* base) {
    uint32_t camera=0,hero=0,world=0,handle=0;
    return pc::ShoulderCameraEnabled() && orbit.positioned && orbit.base==base &&
        orbit.stack==ctx.esp && Field(base,ctx.esp,0xc,camera) && camera==orbit.camera &&
        Owner(base,camera,hero,world,handle) && hero==orbit.hero &&
        world==orbit.world && handle==orbit.handle;
}

void MinorityShoulderPublish(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled() || !orbit.positioned || orbit.base != base ||
        ctx.esp > UINT32_MAX - 4 || ctx.esp + 4 != orbit.stack) return;
    uint32_t camera = 0, pointer = 0, hero = 0, world = 0, handle = 0;
    Vec3 corrected{};
    std::array<Vec3, 4> history{};
    if (!Field(base, ctx.esp, 0x10, camera) || camera != orbit.camera || ctx.ecx != camera ||
        !Read(base, ctx.esp, pointer) || pointer != orbit.stack + 0x10 ||
        !Read(base, pointer, corrected) || !Finite(corrected) ||
        !Owner(base, camera, hero, world, handle) || hero != orbit.hero || world != orbit.world || handle != orbit.handle ||
        !Field(base, camera, 0x3f4, history)) return;
    // Averaging old orbit positions cuts through the hero on fast turns; only reuse the wall-tested result.
    history.fill(corrected);
    std::memcpy(base + camera + 0x3f4, history.data(), sizeof(history));
    orbit.collision_distance = std::hypot(corrected.x-orbit.collision_anchor.x,
        corrected.y-orbit.collision_anchor.y,corrected.z-orbit.collision_anchor.z);
    orbit.collision_valid = std::isfinite(orbit.collision_distance);
    orbit.collision_corrected = corrected;
    orbit.collision_blocked = orbit.collision_holding ||
        std::hypot(corrected.x-orbit.collision_requested.x,corrected.y-orbit.collision_requested.y,
                   corrected.z-orbit.collision_requested.z)>.00001f;
    // Opacity is consumed only by the current hero's native actor submission.
    orbit.body_opacity=std::clamp(.35f+.65f*(orbit.collision_distance-.45f)/.9f,.35f,1.f);
    orbit.published = true;
    orbit.aim_valid = true;
    // Reticle lifetime follows the armed camera, including idle frames without aim commands.
    if (orbit.armed && !orbit.unavailable) pc::FirearmReticle(orbit.serial, orbit.epoch);
}

void MinorityShoulderLook(X86Context& ctx, uint8_t* base) {
    if (!pc::ShoulderCameraEnabled() || restore.base || !orbit.positioned || !orbit.published ||
        orbit.base != base || orbit.stack != ctx.esp) return;
    uint32_t camera = 0, hero = 0, world = 0, handle = 0;
    Vec3 target{}, position{};
    if (!Field(base, ctx.esp, 0xc, camera) || camera != orbit.camera ||
        !Owner(base, camera, hero, world, handle) || hero != orbit.hero || world != orbit.world || handle != orbit.handle ||
        !Field(base, camera, 0x214, target) || !Field(base, camera, 0x44, position) ||
        !Finite(target) || !Finite(position)) return;
    const Vec3 forward = Direction();
    const Vec3 framed{position.x + forward.x * kRadius, position.y + forward.y * kRadius,
                      position.z + forward.z * kRadius};
    if (!Finite(framed)) return;
    restore = {base, camera, ctx.esp, target};
    // Combat keeps its native targets, but cannot rotate the player's view.
    std::memcpy(base + camera + 0x214, &framed, sizeof(framed));
    static std::atomic<unsigned> rows{0};
    if (Trace(rows))
        LOGR("CAMERA event=shoulder_look camera=%08X yaw=%.5f pitch=%.5f restore=next_instruction samples=bounded", camera, orbit.yaw, orbit.pitch);
}

void MinorityShoulderLookDone(X86Context& ctx, uint8_t* base) {
    if (restore.base != base || restore.stack != ctx.esp) return;
    uint32_t camera = 0;
    Vec3 current{};
    if (Field(base, ctx.esp, 0xc, camera) && camera == restore.camera &&
        Field(base, camera, 0x214, current)) {
        std::memcpy(base + camera + 0x214, &restore.target, sizeof(restore.target));
        orbit.view_completed = orbit.published;
    }
    restore = {};
    orbit.positioned = orbit.published = false;
}

bool MinorityShoulderCornerReset(X86Context& ctx,uint8_t* base) {
    uint32_t camera=0,hero=0,world=0,handle=0;
    // The native two-ray unstick path runs AFTER the wall-tested shoulder view.
    // Its full camera reset must not replace a successfully completed view.
    return pc::ShoulderCameraEnabled() && orbit.view_completed && orbit.base==base &&
        orbit.stack==ctx.esp && Field(base,ctx.esp,0xc,camera) && camera==orbit.camera &&
        Owner(base,camera,hero,world,handle) && hero==orbit.hero &&
        world==orbit.world && handle==orbit.handle;
}

float MinorityShoulderBodyOpacity(uint8_t* base,uint32_t actor) {
    uint32_t hero=0,world=0,handle=0;
    if(!pc::ShoulderCameraEnabled() || !orbit.view_completed || orbit.base!=base || actor!=orbit.hero ||
       !Owner(base,orbit.camera,hero,world,handle) || hero!=actor || world!=orbit.world || handle!=orbit.handle)return 1.f;
    return orbit.body_opacity;
}
