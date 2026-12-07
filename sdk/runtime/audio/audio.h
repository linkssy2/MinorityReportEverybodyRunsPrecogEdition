#pragma once
#include <cstdint>
#include <functional>
#include <atomic>
#include <algorithm>
#include <cmath>

namespace audio {

constexpr uint32_t kRate = 48000;

inline std::atomic<uint32_t> output_channels{2};
inline std::atomic<uint32_t> requested_output{UINT32_MAX};
inline std::atomic<bool> output_change_failed{false};
inline std::atomic<uint64_t> output_request_serial{0};
inline void RequestOutput(uint32_t output) { if (output <= 2) { output_change_failed.store(false); requested_output.store(output); ++output_request_serial; } }
inline uint32_t DeviceChannels(uint32_t mask, uint32_t requested) {
    if (!requested || (mask & 0xF) != 0xF || ((mask & 0x30) != 0x30 && (mask & 0x600) != 0x600)) return 2;
    return requested == 2 && (mask & 0x63F) == 0x63F ? 8 : 6;
}
inline void RouteFrame(const float* bins, float* out, uint32_t channels) {
    constexpr float fold = 0.7071067811865475f;
    if (channels == 2) {
        out[0] = bins[0] + 0.707f * (bins[2] + bins[4]);
        out[1] = bins[1] + 0.707f * (bins[2] + bins[5]);
    } else {
        std::copy_n(bins, 6, out);
        if (channels == 8) {
            out[6] = out[4] *= fold;
            out[7] = out[5] *= fold;
        }
    }
    for (uint32_t i = 0; i < channels; ++i) out[i] = std::isfinite(out[i]) ? std::clamp(out[i], -1.f, 1.f) : 0.f;
}
// Only the output thread changes the interleaved frame width between renders.
void StartOutput(std::function<void(float* out, uint32_t frames)> render);

}  // namespace audio
