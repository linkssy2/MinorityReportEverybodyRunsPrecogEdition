#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"

#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

namespace {
using Clock = std::chrono::steady_clock;
constexpr unsigned kLineLimit = 30000;
unsigned lines = 0;
unsigned calls = 0, invalid_reads = 0, full_samples = 0;
std::mutex trace_mutex;

bool Enabled() {
    static const bool enabled = [] {
        const char* value = diag::Environment("MR_PROGRESSION_TRACE");
        return value && std::strcmp(value, "1") == 0;
    }();
    return enabled;
}

bool Readable(uint32_t address, uint32_t size) {
    if (!address || !size || address > UINT32_MAX - (size - 1)) { ++invalid_reads; return false; }
    const uint32_t end = address + size - 1;
    for (uint32_t page = address & ~(mem::kPage - 1);;) {
        if (!mem::IsCommitted(page)) { ++invalid_reads; return false; }
        if (page == (end & ~(mem::kPage - 1))) return true;
        page += mem::kPage;
    }
}

unsigned long long ThreadId() {
    return static_cast<unsigned long long>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
}

template<class Probe> void Trace(Probe probe) {
    if (!Enabled()) return;
    // Event entrypoints may also be called by a guest worker. Serialize only the
    // opt-in diagnostics; production gameplay never takes this lock.
    const std::lock_guard lock(trace_mutex);
    if (lines >= kLineLimit) return;
    ++calls;
    probe();
    if (lines >= kLineLimit)
        LOGR("PROGRESSION phase=limit lines=%u calls=%u invalid_reads=%u full_samples=%u further_logging=disabled",
             lines, calls, invalid_reads, full_samples);
}

uint32_t Word(uint8_t* base, uint32_t address) {
    uint32_t value;
    std::memcpy(&value, base + address, sizeof(value));
    return value;
}

void Event(const char* phase, uint32_t object, uint32_t event, uint32_t source, uint8_t* base) {
    if (!Readable(object, 0x1c)) return;
    ++lines;
    LOGR("PROGRESSION phase=%s thread=%llX object=%08X handle=%08X type=%u flags=%08X event=%04X source=%08X",
         phase, ThreadId(), object, Word(base, object + 0x10), Word(base, object + 0x18),
         Word(base, object + 0x14), event, source);
}

struct Snapshot {
    uint32_t object = 0, handle = 0, entity = 0, state = 0, flags = 0;
    Clock::time_point last{};
};
std::array<Snapshot, 512> snapshots{};

void Sample(const char* kind, uint32_t object, uint32_t entity, bool door, uint8_t* base) {
    if (!Readable(object, door ? 0x58 : 0x40) ||
        Word(base, object) != (door ? 0x287d90u : 0x2880b8u)) return;
    const uint32_t handle = Word(base, object + 0x10);
    const uint32_t state = door ? Word(base, object + 0x38) : 0;
    const uint32_t flags = Word(base, object + 0x3c);
    Snapshot* sample = nullptr;
    for (auto& row : snapshots) {
        if (row.object == object) { sample = &row; break; }
        if (!row.object && !sample) sample = &row;
    }
    if (!sample) { ++full_samples; return; }
    const auto now = Clock::now();
    if (sample->object == object && sample->handle == handle && sample->entity == entity &&
        sample->state == state && sample->flags == flags && now - sample->last < std::chrono::seconds(1)) return;
    *sample = {object, handle, entity, state, flags, now};
    float position[3]{};
    bool valid_position = false;
    if (Readable(entity, 0x58)) {
        const uint32_t transform = Word(base, entity + 0x54);
        if (Readable(transform, 0x3c)) {
            std::memcpy(position, base + transform + 0x30, sizeof(position));
            valid_position = true;
        }
    }
    ++lines;
    LOGR("PROGRESSION phase=%s thread=%llX object=%08X handle=%08X entity_handle=%08X entity=%08X "
         "state=%u flags=%08X position_valid=%u xyz=%.3f,%.3f,%.3f",
         kind, ThreadId(), object, handle, Word(base, object + (door ? 0x54 : 0x38)), entity,
         state, flags, unsigned(valid_position), position[0], position[1], position[2]);
}
}  // namespace

void MinorityProgressionEmit(X86Context& ctx, uint8_t* base) {
    Trace([&] {
        if (Readable(ctx.esp, 8)) Event("emit", ctx.ecx, Word(base, ctx.esp + 4), 0, base);
    });
}

void MinorityProgressionDeliver(X86Context& ctx, uint8_t* base) {
    Trace([&] {
        if (Readable(ctx.esp, 16)) Event("deliver_attempt", Word(base, ctx.esp + 4), Word(base, ctx.esp + 8), Word(base, ctx.esp + 12), base);
    });
}

void MinorityProgressionDoor(X86Context& ctx, uint8_t* base) {
    Trace([&] {
        // 0x65F33: original lookup returned EAX; the saved door receiver is at ESP.
        if (Readable(ctx.esp, 4)) Sample("door", Word(base, ctx.esp), ctx.eax, true, base);
    });
}

void MinorityProgressionActor(X86Context& ctx, uint8_t* base) {
    Trace([&] {
        // 0x6D4B6: original lookup returned EAX; saved actor receiver is at ESP+8.
        if (Readable(ctx.esp, 12)) Sample("actor", Word(base, ctx.esp + 8), ctx.eax, false, base);
    });
}
