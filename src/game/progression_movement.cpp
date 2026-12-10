#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace {
constexpr unsigned kPathLineLimit = 4096;
unsigned path_lines = 0;
std::mutex path_mutex;
bool PathTracing() {
    static const bool value = [] {
        const char* v = diag::Environment("MR_PROGRESSION_TRACE");
        return v && std::strcmp(v, "1") == 0;
    }();
    return value;
}
template<class T> bool ReadPath(uint8_t* base, uint32_t address, T& value) {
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
template<class T> bool PathField(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && ReadPath(base, object + offset, value);
}
uint32_t PathWord(uint8_t* base, uint32_t object, uint32_t offset = 0) {
    uint32_t value = 0; PathField(base, object, offset, value); return value;
}
float PathFloat(uint8_t* base, uint32_t object, uint32_t offset = 0) {
    float value = 0; PathField(base, object, offset, value); return value;
}
struct PathPoint { float x = 0, y = 0, z = 0; };
bool PathPosition(uint8_t* base, uint32_t entity, PathPoint& point) {
    return PathField(base, PathWord(base, entity, 0x54), 0x30, point) &&
        std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}
uint32_t PathEntity(uint8_t* base, uint32_t handle) {
    const uint32_t manager = PathWord(base, 0x2db9f8);
    const uint32_t slot = ((handle >> 3) & 0x3ff) * 8;
    uint32_t generation = 0, entity = 0;
    if (!handle || !PathField(base, manager, 0xa4 + slot, generation) || generation != handle >> 13 ||
        !PathField(base, manager, 0xa0 + slot, entity) || PathWord(base, entity, 0x134) != handle) return 0;
    return entity;
}
struct PathSample {
    uint8_t* base = nullptr;
    uint32_t task = 0, owner = 0, id = 0, nodes = 0, count = 0;
    unsigned calls = 0;
    float elapsed = 0;
    uint32_t last_segment = 0;
};
std::array<PathSample, 128> path_samples{};
unsigned next_path_sample = 0;
PathSample& PathRecord(uint8_t* base, uint32_t task) {
    const uint32_t owner = PathWord(base, task, 0xc), id = PathWord(base, task, 0x14);
    const uint32_t nodes = PathWord(base, task, 0x34), count = PathWord(base, task, 0x38);
    for (auto& sample : path_samples)
        if (sample.base == base && sample.task == task && sample.owner == owner && sample.id == id &&
            sample.nodes == nodes && sample.count == count) return sample;
    auto& sample = path_samples[next_path_sample++ % path_samples.size()];
    sample = {base, task, owner, id, nodes, count};
    return sample;
}
template<class F> void PathTrace(F function) {
    if (!PathTracing()) return;
    const std::lock_guard lock(path_mutex);
    if (path_lines >= kPathLineLimit) return;
    function();
    if (path_lines == kPathLineLimit)
        LOGR("PROGRESSION_PATH phase=limit rows=%u further_logging=disabled", path_lines);
}
void PathLog(const char* phase, uint8_t* base, uint32_t task, uint32_t entity,
             uint32_t segment, float dt, const PathPoint* requested = nullptr) {
    if (PathWord(base, task) != 0x28c604) return;
    uint16_t flags = 0; PathField(base, task, 0x12, flags);
    const uint32_t handle = PathWord(base, task, 0xc);
    if (!entity) entity = PathEntity(base, handle);
    const uint32_t entity_handle = PathWord(base, entity, 0x134);
    if (entity && entity_handle != handle) return;
    const uint32_t nodes = PathWord(base, task, 0x34), count = PathWord(base, task, 0x38);
    PathPoint position{}, endpoint{};
    const bool position_valid = PathPosition(base, entity, position);
    bool end_valid = false;
    if (count && count <= 4096) end_valid = PathField(base, nodes, (count - 1) * 0x14, endpoint);
    const float distance = position_valid && end_valid ?
        std::hypot(position.x - endpoint.x, position.z - endpoint.z) : -1.0f;
    const uint32_t world = PathWord(base, 0x2dafe8);
    const uint32_t body = PathWord(base, entity, 0x130);
    uint8_t fast_forward = 0; ReadPath(base, 0x2dc580, fast_forward);
    ++path_lines;
    LOGR("PROGRESSION_PATH phase=%s task=%08X task_id=%08X owner=%08X entity=%08X actor_handle=%08X "
         "flags=%04X nodes=%08X count=%u segment=%08X last_segment=%u dt=%.9f world_dt=%.9f frame=%u fast_forward=%u "
         "position_valid=%u xyz=%.5f,%.5f,%.5f end_valid=%u end=%.5f,%.5f,%.5f distance_xz=%.5f "
         "progress=%.6f length=%.6f tolerance=%.6f speed=%.6f mode=%u body_state=%u "
         "requested_valid=%u requested=%.5f,%.5f,%.5f",
         phase, task, PathWord(base, task, 0x14), handle, entity, PathWord(base, entity, 0x138),
         unsigned(flags), nodes, count, segment,
         unsigned(count && count <= 4096 && nodes <= UINT32_MAX - (count - 1) * 0x14 && segment == nodes + (count - 1) * 0x14),
         dt, PathFloat(base, world, 0x17c), PathWord(base, 0x2db034), unsigned(fast_forward),
         unsigned(position_valid), position.x, position.y, position.z, unsigned(end_valid), endpoint.x, endpoint.y, endpoint.z, distance,
         PathFloat(base, task, 0x30), PathFloat(base, task, 0x2c), PathFloat(base, task, 0x24),
         PathFloat(base, task, 0x18), PathWord(base, task, 0x20), PathWord(base, body, 0x30),
         unsigned(requested != nullptr), requested ? requested->x : 0, requested ? requested->y : 0, requested ? requested->z : 0);
}
} // namespace

void MinorityProgressionPathBuilt(X86Context& ctx, uint8_t* base) {
    PathTrace([&] {
        // F13DA: path constructor finished; ESI owns task, original arg3 is ESP+68.
        PathPoint requested{};
        const bool valid = ReadPath(base, PathWord(base, ctx.esp, 0x68), requested);
        PathLog("built", base, ctx.esi, 0, 0, 0, valid ? &requested : nullptr);
    });
}
void MinorityProgressionPathSample(X86Context& ctx, uint8_t* base) {
    PathTrace([&] {
        // F0B14 precedes both invalid-segment exits; current progress has not yet been stored.
        if (PathWord(base, ctx.esi) != 0x28c604) return;
        auto& sample = PathRecord(base, ctx.esi);
        sample.last_segment = ctx.ebp;
        const float dt = PathFloat(base, ctx.esp, 0x68);
        if (std::isfinite(dt) && dt > 0) sample.elapsed += dt;
        if (++sample.calls > 4 && sample.elapsed < .25f && ctx.ebp) return;
        sample.elapsed = 0;
        PathLog("sample", base, ctx.esi, PathWord(base, ctx.esp, 0x60), ctx.ebp, dt);
    });
}
void MinorityProgressionPathFinish(X86Context& ctx, uint8_t* base) {
    PathTrace([&] {
        if (PathWord(base, ctx.esi) != 0x28c604) return;
        const auto& sample = PathRecord(base, ctx.esi);
        PathLog("finish", base, ctx.esi, PathWord(base, ctx.esp, 0x60), sample.last_segment, PathFloat(base, ctx.esp, 0x68));
    });
}
void MinorityProgressionWaypointEnd(X86Context& ctx, uint8_t* base) {
    PathTrace([&] {
        // CC1A0 sends OnWaypointDone even when an underlying route task ended unsuccessfully.
        const uint32_t entity = PathWord(base, ctx.esp, 4);
        if (!entity || !PathWord(base, entity, 0x134)) return;
        PathPoint position{};
        const bool valid = PathPosition(base, entity, position);
        uint8_t fast_forward = 0; ReadPath(base, 0x2dc580, fast_forward);
        ++path_lines;
        LOGR("PROGRESSION_PATH phase=waypoint_end goal=%08X goal_vtable=%08X entity=%08X owner=%08X actor_handle=%08X "
             "position_valid=%u xyz=%.5f,%.5f,%.5f frame=%u fast_forward=%u",
             ctx.ecx, PathWord(base, ctx.ecx), entity, PathWord(base, entity, 0x134), PathWord(base, entity, 0x138),
             unsigned(valid), position.x, position.y, position.z, PathWord(base, 0x2db034), unsigned(fast_forward));
    });
}
