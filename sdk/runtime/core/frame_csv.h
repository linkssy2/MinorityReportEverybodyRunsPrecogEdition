#pragma once
#include <windows.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#include "core/log.h"

namespace diag {

#ifdef XBE_QUIET_RELEASE
class FrameCsv {
public:
    uint64_t Now() const { return 0; }
    void Record(uint32_t, uint32_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t) {}
};
#else

// Diagnostic title-thread Swap cadence; these timestamps do not measure displayed-frame or simulation cadence.
class FrameCsv {
public:
    static constexpr uint32_t kLimit = 36000, kFlushEvery = 120;
    static std::filesystem::path EnvironmentPath() {
        const wchar_t* path = _wgetenv(L"XBE_FRAME_CSV");
        return path ? std::filesystem::path(path) : std::filesystem::path{};
    }
    explicit FrameCsv(const std::filesystem::path& path = EnvironmentPath(), uint32_t limit = kLimit) : limit_(limit) {
        if (path.empty() || !limit_) return;
        int fd = -1;
        // Exclusive creation preserves earlier sessions, including a same-name file from a failed run.
        int error = _wsopen_s(&fd, path.c_str(), _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY, _SH_DENYWR, _S_IREAD | _S_IWRITE);
        if (error) { LOGR("frame csv: could not create XBE_FRAME_CSV (error %d); recording disabled", error); return; }
        file_ = _fdopen(fd, "wb");
        if (!file_) { _close(fd); LOGR("frame csv: stream open failed; recording disabled"); return; }
        std::setvbuf(file_, buffer_.data(), _IOFBF, buffer_.size());
        const auto steady = ClockNs();
        const auto unix_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        std::fprintf(file_, "# schema=1 source=title_thread_D3DDevice_Swap_entry unit=nanoseconds\n"
                           "# pid=%lu monotonic_origin_ns=%llu unix_origin_ns=%lld cap=%u flush_every=%u\n"
                           "# intervals_include_prior_recording_overhead; present_call_can_wait_for_previous_frame; not_display_or_simulation_FPS\n"
                           "swap_index,thread_id,entry_ns,interval_ns,pre_present_ns,present_call_ns,pace_call_ns,swap_body_ns\n",
                     GetCurrentProcessId(), static_cast<unsigned long long>(steady), static_cast<long long>(unix_ns), limit_, kFlushEvery);
        if (std::fflush(file_) || std::ferror(file_)) { Close("header write failed"); return; }
        active_.store(true, std::memory_order_relaxed);
        LOGR("frame csv: recording title-thread Swap intervals, cap %u; buffered diagnostic I/O every %u samples", limit_, kFlushEvery);
    }
    ~FrameCsv() { std::lock_guard<std::mutex> lock(mutex_); Close("normal close"); }
    uint64_t Now() const { return active_.load(std::memory_order_relaxed) ? ClockNs() : 0; }
    void Record(uint32_t frame, uint32_t thread, uint64_t start, uint64_t present_begin,
                uint64_t present_end, uint64_t paced, uint64_t end) {
        if (!start) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!file_) return;
        if (owner_ && owner_ != thread) { Close("multiple Swap producer threads; stopped"); return; }
        owner_ = thread;
        if (start < previous_ || present_begin < start || present_end < present_begin || paced < present_end || end < paced) {
            Close("nonmonotonic timestamps; stopped"); return;
        }
        const uint64_t interval = previous_ ? start - previous_ : 0;
        const int written = std::fprintf(file_, "%u,%u,%llu,%llu,%llu,%llu,%llu,%llu\n", frame, thread,
            static_cast<unsigned long long>(start), static_cast<unsigned long long>(interval),
            static_cast<unsigned long long>(present_begin - start), static_cast<unsigned long long>(present_end - present_begin),
            static_cast<unsigned long long>(paced - present_end), static_cast<unsigned long long>(end - start));
        previous_ = start;
        ++samples_;
        // shortcut: synchronous flush every 120 samples can perturb cadence; use an async queue for sustained profiling.
        if (written < 0 || (samples_ % kFlushEvery == 0 && std::fflush(file_)) || std::ferror(file_)) {
            Close("write failed; stopped"); return;
        }
        if (samples_ == limit_) Close("sample cap reached");
    }
private:
    static uint64_t ClockNs() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    void Close(const char* reason) {
        active_.store(false, std::memory_order_relaxed);
        if (!file_) return;
        const int result = std::fclose(file_);
        file_ = nullptr;
        LOGR("frame csv: %s, %u samples; close %s", reason, samples_, result ? "failed" : "OK");
    }
    std::array<char, 16384> buffer_{};
    std::FILE* file_ = nullptr;
    std::atomic<bool> active_{false};
    std::mutex mutex_;
    uint32_t limit_, owner_ = 0, samples_ = 0;
    uint64_t previous_ = 0;
};

#endif
}  // namespace diag
