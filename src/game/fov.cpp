#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

float MinorityShoulderAimScale(uint8_t*, uint32_t);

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
}  // namespace

void MinorityGameplayFov(X86Context& ctx, uint8_t* base) {
    const float scale = pc::GameplayFovScale();
    if (!std::isfinite(scale) || scale < 0.8f || scale > 1.25f ||
        (scale == 1.f && !pc::ShoulderCameraEnabled())) return;

    uint32_t manager = 0, outer = 0, flow = 0, vtable = 0, state = 0;
    uint8_t render_flags = 0;
    if (!Read(base, 0x2df858, manager) || !Read(base, manager, outer) || outer != 3 ||
        !Field(base, manager, 0x10, flow) || !Read(base, flow, vtable) || vtable != 0x2896e4 ||
        !Field(base, flow, 0xc, state) || state != 3 ||
        !Field(base, flow, 0x16, render_flags) || (render_flags & 2)) return;

    uint32_t camera = 0, chase = 0, game = 0, active = 0, world = 0, game_world = 0;
    uint32_t world_camera = 0, hero = 0, target = 0, hero_handle = 0, mode = 0, requested = 0, flags = 0;
    float letterbox = 0, authored = 0, published = 0;
    if (!Field(base, ctx.esp, 0x10, camera) || !Read(base, camera, vtable) || vtable != 0x286f10 ||
        !Read(base, 0x2dbd1c, chase) || camera != chase ||
        !Read(base, 0x2dbc08, game) || !Field(base, game, 0x50, active) || camera != active ||
        !Read(base, 0x2dafe8, world) || !Field(base, game, 0x40, game_world) || world != game_world ||
        !Field(base, world, 0x114, world_camera) || camera != world_camera ||
        !Field(base, world, 0x110, hero) || !Field(base, hero, 0x134, hero_handle) ||
        !Field(base, camera, 0x174, target) || target != hero_handle ||
        !Field(base, camera, 0x330, requested) || requested != 6 ||
        !Field(base, camera, 0x338, mode) || mode != 4 ||
        !Field(base, camera, 0x2cc, flags) || (flags & 2) ||
        !Read(base, 0x2dbe84, letterbox) || letterbox != 0.0f ||
        !Field(base, camera, 0x3f0, authored) || !Field(base, game, 0x30, published) ||
        !std::isfinite(authored) || authored <= 0.0f || authored >= 3.14159265358979323846 ||
        std::memcmp(&authored, &published, sizeof(authored)) != 0) return;

    // Chase update has returned; its two branches published authored radians.
    // Keep the source intact so later updates never compound the PC scale.
    const float aim = MinorityShoulderAimScale(base, camera);
    if (!std::isfinite(aim) || aim < .65f || aim > 1.f) return;
    if (scale == 1.f && aim == 1.f) return;
    const float adjusted = float(2.0 * std::atan(std::tan(double(authored) * 0.5) * scale * aim));
    if (!std::isfinite(adjusted)) return;
    std::memcpy(base + game + 0x30, &adjusted, sizeof(adjusted));
    static const bool trace = [] {
        const char* value = diag::Environment("MR_FOV_TRACE");
        return value && std::strcmp(value, "1") == 0;
    }();
    static std::atomic<unsigned> rows{0};
    if (trace && rows.load(std::memory_order_relaxed) < 3 &&
        rows.fetch_add(1, std::memory_order_relaxed) < 3)
        LOGR("FOV camera=%08X world=%08X hero=%08X mode=%u original_radians=%.6f effective_radians=%.6f width_scale=%.2f samples=first3",
             camera, world, hero, mode, authored, adjusted, scale);
}
