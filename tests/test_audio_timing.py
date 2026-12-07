"""Compile actual diagnostic fragments with a fake clock; never initialize audio."""
from pathlib import Path
import re
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
source = (root / 'sdk/runtime/audio/xaudio2.cpp').read_text()
report = source.split('// MR_TIMING_REPORT_BEGIN\n', 1)[1].split('// MR_TIMING_REPORT_END', 1)[0]
enabled = re.search(r'const bool timing_trace = (.*);', source).group(1)
flags = re.search(r'voice->GetState\(&st, (.*)\);', source).group(1)
submit = re.search(r'            if \(timing_trace && SUCCEEDED\(submitted_status\)\) submitted \+= kFrames;', source).group()
assert source.count('render(b, kFrames);') == 1
assert source.count('voice->SubmitSourceBuffer(&xb)') == 1
assert 'constexpr uint32_t kMinQueued = 3;' in source
assert 'constexpr uint32_t kMaxQueued = 10;' in source
fixture = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
constexpr unsigned XAUDIO2_VOICE_NOSAMPLESPLAYED = 0x100;
constexpr unsigned kFrames = 480;
#define SUCCEEDED(status) ((status) >= 0)
uint64_t clock_ms = 0;
int clock_reads = 0, logs = 0;
uint64_t logged_submitted = 0, logged_played = 0, logged_underruns = 0;
unsigned logged_depth = 0, logged_queued = 0;
uint64_t GetTickCount64() { ++clock_reads; return clock_ms; }
void LOGR(const char*, unsigned long long, unsigned long long submitted, unsigned long long played,
          unsigned queued, unsigned depth, unsigned long long underruns) {
    ++logs; logged_submitted = submitted; logged_played = played; logged_queued = queued;
    logged_depth = depth; logged_underruns = underruns;
}
bool Enabled(const char* trace_env) { return ENABLE_EXPRESSION; }
unsigned Flags(bool timing_trace) { return FLAGS_EXPRESSION; }
struct Harness {
    bool timing_trace;
    uint64_t submitted = 0, underruns = 0, last_report = 0;
    bool was_empty = false;
    void Observe(unsigned n, unsigned queued, uint64_t played, unsigned depth) {
        struct { unsigned BuffersQueued; uint64_t SamplesPlayed; } st{queued, played};
        REPORT_FRAGMENT
    }
    void Submit(int submitted_status) { SUBMIT_FRAGMENT }
};
int main() {
    assert(!Enabled(nullptr) && !Enabled("") && !Enabled("0") && !Enabled("10") && Enabled("1"));
    assert(Flags(false) == XAUDIO2_VOICE_NOSAMPLESPLAYED && Flags(true) == 0);
    Harness disabled{false}; clock_ms = 10000;
    disabled.Observe(1, 0, UINT64_MAX, 10); disabled.Submit(0);
    assert(clock_reads == 0 && logs == 0 && disabled.submitted == 0 && disabled.underruns == 0);
    Harness trace{true};
    trace.Observe(0, 0, 0, 3);
    assert(logs == 1 && trace.underruns == 0); // empty startup is not an underrun
    trace.Submit(0); trace.Submit(-1);
    assert(trace.submitted == 480);
    clock_ms = 10050; trace.Observe(1, 0, 480, 4); trace.Observe(1, 0, 480, 5);
    assert(trace.underruns == 1 && logs == 1); // consecutive empty observations count once
    trace.Observe(2, 1, 480, 5); trace.Observe(3, 0, 960, 6);
    assert(trace.underruns == 2 && logs == 1);
    trace.submitted = (1ull << 33) + 480;
    clock_ms = 10999; trace.Observe(4, 3, 123, 6); assert(logs == 1);
    clock_ms = 11000; trace.Observe(4, 3, (1ull << 33), 6);
    assert(logs == 2 && logged_submitted == trace.submitted && logged_played == (1ull << 33));
    assert(logged_depth == 6 && logged_queued == 3 && logged_underruns == 2);
}
'''
for marker, value in [('ENABLE_EXPRESSION', enabled), ('FLAGS_EXPRESSION', flags),
                      ('REPORT_FRAGMENT', report), ('SUBMIT_FRAGMENT', submit)]:
    fixture = fixture.replace(marker, value)
area = root / 'analysis/audio-timing-test'
area.mkdir(exist_ok=True)
(area / 'fixture.cpp').write_text(fixture)
compiler = shutil.which('clang++')
assert compiler, 'An installed clang++ compiler is required'
exe = area / 'audio_timing_test.exe'
subprocess.run([compiler, '-std=c++20', str(area / 'fixture.cpp'), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
print('PASS: actual audio telemetry fragments, disabled gate, report cadence, 64-bit counters and empty-queue transitions; no audio device initialized')
