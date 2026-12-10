#include "core/log.h"
#include "../common/pc_controls.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace {
using Clock = std::chrono::steady_clock;

bool Enabled() {
    static const bool enabled = [] {
        const char* value = diag::Environment("MR_TIMING_TRACE");
        return value && std::strcmp(value, "1") == 0;
    }();
    return enabled;
}

struct Samples {
    bool started = false;
    Clock::time_point first{}, last{};
    uint64_t total_frames = 0, frames = 0, over_100ms = 0, invalid = 0;
    double total_sim = 0, sim = 0, max_dt = 0;
};

template<class T> bool WheelRead(uint8_t* base,uint32_t address,T& value) {
    if(!base||!address||address>UINT32_MAX-sizeof(T)+1)return false;
    for(uint32_t page=address&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==((address+sizeof(T)-1)&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+address,sizeof(T));return true;
}
struct WheelTime {uint8_t* base=nullptr;uint32_t stack=0;float dt=0;};
thread_local WheelTime wheel_time;
void WheelTimeBegin(X86Context& ctx,uint8_t* base) {
    uint32_t world=0,flow=0,outer=0,child=0,inner=0;float dt=0;
    if(wheel_time.base || !WheelRead(base,0x2dafe8,world)||ctx.ecx!=world||!pc::WeaponWheelSlow(world)||
       !WheelRead(base,0x2df858,flow)||!WheelRead(base,flow,outer)||outer!=3||flow>UINT32_MAX-0x10||
       !WheelRead(base,flow+0x10,child)||!child||child>UINT32_MAX-0xc||!WheelRead(base,child+0xc,inner)||inner!=3||
       ctx.esp>UINT32_MAX-4||!WheelRead(base,ctx.esp+4,dt)||!std::isfinite(dt)||dt<=0||dt>.100001f)return;
    wheel_time={base,ctx.esp,dt};const float scaled=dt*.2f;std::memcpy(base+ctx.esp+4,&scaled,4);
}

// These three title routines run on the main game thread. Only read guest state.
void Sample(Samples& s, const char* phase, float dt, uint8_t* base) {
    const auto now = Clock::now();
    if (!s.started) {
        s.started = true;
        s.first = s.last = now;
        return;
    }
    ++s.total_frames;
    ++s.frames;
    if (std::isfinite(dt) && dt >= 0) {
        s.total_sim += dt;
        s.sim += dt;
        s.max_dt = std::max(s.max_dt, double(dt));
        s.over_100ms += dt > 0.100001f;
    } else {
        ++s.invalid;
    }
    const double seconds = std::chrono::duration<double>(now - s.last).count();
    if (seconds < 1.0) return;
    const uint32_t settings = X86_MEM32(0x002DFEA8);
    const bool valid_settings = settings && settings <= UINT32_MAX - 0x12b &&
        mem::IsCommitted(settings + 0x128) && mem::IsCommitted(settings + 0x12b);
    const int frame_lock = valid_settings ? int(X86_MEM32(settings + 0x128)) : -1;
    LOGR("TIMING phase=%s wall_total=%.6f sim_total=%.6f frames_total=%llu "
         "wall_window=%.6f sim_window=%.6f frames_window=%llu max_dt=%.6f "
         "over_100ms=%llu invalid=%llu frame_lock=%d vblank_divisor=%u",
         phase, std::chrono::duration<double>(now - s.first).count(), s.total_sim,
         static_cast<unsigned long long>(s.total_frames), seconds, s.sim,
         static_cast<unsigned long long>(s.frames), s.max_dt,
         static_cast<unsigned long long>(s.over_100ms),
         static_cast<unsigned long long>(s.invalid), frame_lock, X86_MEM32(0x002F6FD0));
    s.last = now;
    s.frames = s.over_100ms = s.invalid = 0;
    s.sim = s.max_dt = 0;
}
}  // namespace

void MinorityTimingRaw(X86Context& ctx, uint8_t* base) {
    if (!Enabled()) return;
    static Samples samples;
    // 0x38E6A: the elapsed QPC value was just stored at [esp+0x14].
    Sample(samples, "raw", X86_MEMF32(ctx.esp + 0x14), base);
}

void MinorityTimingAccepted(X86Context& ctx, uint8_t* base) {
    if (!Enabled()) return;
    static Samples samples;
    // 0x1D6380: cdecl float dt after FRAME_LOCK and the 0.1-second clamp.
    Sample(samples, "accepted", X86_MEMF32(ctx.esp + 4), base);
}

void MinorityTimingWorld(X86Context& ctx, uint8_t* base) {
    WheelTimeBegin(ctx,base);
    if (!Enabled()) return;
    static Samples samples;
    // 0x23810: thiscall world::frame_advance(float); this dt reaches lipsync.
    Sample(samples, "world", X86_MEMF32(ctx.esp + 4), base);
}

void MinorityWeaponWheelTimeEnd(X86Context& ctx,uint8_t* base) {
    if(wheel_time.base==base && wheel_time.stack==ctx.esp) {
        std::memcpy(base+ctx.esp+4,&wheel_time.dt,4);wheel_time={};
    }
}
