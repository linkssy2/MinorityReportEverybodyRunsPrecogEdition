// mixer output through XAudio2
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xaudio2.h>
#include <mmreg.h>
#include "app/app.h"

#include <thread>
#include <vector>
#include <cstdlib>
#include <cstring>

#include "audio/audio.h"
#include "core/log.h"

namespace audio {

void StartOutput(std::function<void(float*, uint32_t)> render) {
    std::thread([render] {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IXAudio2* xa = nullptr;
        IXAudio2MasteringVoice* master = nullptr;
        IXAudio2SourceVoice* voice = nullptr;
        auto stop = [&] {
            if (voice) voice->DestroyVoice();
            if (master) master->DestroyVoice();
            if (xa) xa->Release();
            if (SUCCEEDED(com)) CoUninitialize();
        };
        HRESULT hr = XAudio2Create(&xa, 0, XAUDIO2_DEFAULT_PROCESSOR);
        if (SUCCEEDED(hr)) hr = xa->CreateMasteringVoice(&master);
        if (FAILED(hr)) {
            LOGE("audio: XAudio2 unavailable (%08X), no sound", unsigned(hr));
            stop(); return;
        }
        DWORD mask = 0;
        master->GetChannelMask(&mask);
        uint32_t requested = app::Get().sound_output;
        uint32_t channels = DeviceChannels(mask, requested);
        auto create = [&](IXAudio2SourceVoice** destination, uint32_t width) {
            WAVEFORMATEXTENSIBLE wf{};
            wf.Format.wFormatTag = width > 2 ? WAVE_FORMAT_EXTENSIBLE : WAVE_FORMAT_IEEE_FLOAT;
            wf.Format.nChannels = WORD(width);
            wf.Format.nSamplesPerSec = kRate;
            wf.Format.wBitsPerSample = 32;
            wf.Format.nBlockAlign = WORD(width * sizeof(float));
            wf.Format.nAvgBytesPerSec = kRate * wf.Format.nBlockAlign;
            if (width > 2) {
                wf.Format.cbSize = 22;
                wf.Samples.wValidBitsPerSample = 32;
                wf.dwChannelMask = width == 8 ? 0x63F : 0x3F;
                wf.SubFormat = {WAVE_FORMAT_IEEE_FLOAT, 0, 0x0010, {0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71}};
            }
            return xa->CreateSourceVoice(destination, &wf.Format);
        };
        hr = create(&voice, channels);
        while (FAILED(hr) && channels > 2) {
            channels = channels == 8 ? 6 : 2;
            hr = create(&voice, channels);
        }
        if (SUCCEEDED(hr)) hr = voice->Start();
        if (FAILED(hr)) {
            LOGE("audio: source voice failed (%08X), no sound", unsigned(hr));
            stop(); return;
        }
        output_channels.store(channels, std::memory_order_relaxed);
        LOGR("audio: requested=%u output_channels=%u speaker_mask=%08X", app::Get().sound_output, channels, unsigned(mask));
        constexpr uint32_t kFrames = kRate / 100;
        constexpr uint32_t kMinQueued = 3;
        constexpr uint32_t kMaxQueued = 10;
        // one slot more than can be queued, so the one rendered is never one XAudio2 still reads
        constexpr uint32_t kSlots = kMaxQueued + 1;
        std::vector<float> bufs(kSlots * kFrames * 8);
        uint32_t depth = kMinQueued;
        const char* trace_env = diag::Environment("MR_TIMING_TRACE");
        const bool timing_trace = trace_env && std::strcmp(trace_env, "1") == 0;
        uint64_t submitted = 0, underruns = 0, last_report = 0;
        bool was_empty = false;
        uint64_t handled_request = 0;
        for (uint32_t n = 0;;) {
            const uint64_t request = output_request_serial.load();
            const uint32_t desired = requested_output.load();
            if (desired <= 2 && request != handled_request) {
                handled_request = request;
                requested = desired;
                uint32_t width = DeviceChannels(mask, desired);
                if (width != channels) {
                    IXAudio2SourceVoice* replacement = nullptr;
                    hr = create(&replacement, width);
                    while (FAILED(hr) && width > 2) {
                        width = width == 8 ? 6 : 2;
                        hr = create(&replacement, width);
                    }
                    if (SUCCEEDED(hr)) {
                        // Keep queued storage alive until the old voice has finished reading it.
                        const auto deadline = GetTickCount64() + 500;
                        XAUDIO2_VOICE_STATE draining{};
                        do {
                            voice->GetState(&draining, XAUDIO2_VOICE_NOSAMPLESPLAYED);
                            if (!draining.BuffersQueued) break;
                            Sleep(2);
                        } while (GetTickCount64() < deadline);
                        hr = draining.BuffersQueued ? HRESULT_FROM_WIN32(ERROR_TIMEOUT) : replacement->Start();
                        if (SUCCEEDED(hr)) {
                            voice->DestroyVoice(); voice = replacement; replacement = nullptr;
                            channels = width;
                            std::fill(bufs.begin(), bufs.end(), 0.f);
                            output_channels.store(channels);
                            n = 0; depth = kMinQueued; submitted = 0; was_empty = false;
                        }
                    }
                    if (replacement) replacement->DestroyVoice();
                    output_change_failed.store(FAILED(hr));
                    if (FAILED(hr)) LOGE("audio: live output change failed (%08X), keeping %u channels", unsigned(hr), channels);
                }
                LOGR("audio: live requested=%u output_channels=%u speaker_mask=%08X", desired, channels, unsigned(mask));
            }
            XAUDIO2_VOICE_STATE st;
            voice->GetState(&st, timing_trace ? 0 : XAUDIO2_VOICE_NOSAMPLESPLAYED);
            // a starved voice crackles: queue one buffer more each time, up to kMaxQueued
            if (n && !st.BuffersQueued && depth < kMaxQueued) {
                depth++;
                LOGI("audio: output starved, queueing %u ms", depth * 10);
            }
            // MR_TIMING_REPORT_BEGIN
            if (timing_trace) {
                const bool empty = n && !st.BuffersQueued;
                if (empty && !was_empty) ++underruns;
                was_empty = empty;
                const uint64_t now = GetTickCount64();
                if (now - last_report >= 1000) {
                    LOGR("MR_AUDIO clock_ms=%llu submitted=%llu played=%llu queued=%u depth=%u underruns=%llu",
                         (unsigned long long)now, (unsigned long long)submitted,
                         (unsigned long long)st.SamplesPlayed, st.BuffersQueued, depth,
                         (unsigned long long)underruns);
                    last_report = now;
                }
            }
            // MR_TIMING_REPORT_END
            if (st.BuffersQueued >= depth) {
                Sleep(2);
                continue;
            }
            float* b = &bufs[(n % kSlots) * kFrames * channels];
            render(b, kFrames);
            XAUDIO2_BUFFER xb{};
            xb.AudioBytes = kFrames * channels * sizeof(float);
            xb.pAudioData = reinterpret_cast<const BYTE*>(b);
            const HRESULT submitted_status = voice->SubmitSourceBuffer(&xb);
            if (FAILED(submitted_status)) {
                LOGE("audio: submit failed (%08X), output stopped", unsigned(submitted_status));
                stop(); return;
            }
            if (timing_trace) submitted += kFrames;
            n++;  // only a submitted buffer takes a slot, XAudio2 still reads the queued ones
        }
    }).detach();
}

}  // namespace audio
