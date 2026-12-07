# Shader and pipeline audit — unpublished candidate

## Result

Installation preparation grew from 50 to **176 exact programs**. Whole-session
capture collected 135 sources, including cache hits; 126 are new relative to r7.
All capture SHA256 values match their filenames, and every captured program is
embedded in the current preparation helper. The union retains the previous
captures and production built-ins. This is not full campaign coverage.

The helper passes 176 cold compiles, 176 warm hits, corruption repair,
missing/corrupt source rejection, receipt upgrade invalidation, failed-install
receipt removal, and retry. 138 entries match the development runtime cache
byte-for-byte. The isolated playable fixture also passes --install and
--check-install with 176 hits. The user's regular installation was not changed.

Session4 extended the capture by36 programs (35 logged runtime compiles; capture
also collects disk hits). The 1018.399-second bounded run exited0. Native
campaign Skip level provided a working route without the failing Level Warp.
Observed scenes: Basic Training; Andre Serena; Witwer Arrives; Nikki Jameson
with six successive weapon models/firing effects; Suspect John Anderton
cinematic / Everybody Runs gameplay; Bear's Cave Mosely encounter; Jetpack
Escape cinematic/gameplay with jetpack and enemy sonic effects; Welcome to
Mall City subway; next outdoor plaza with water, foliage and animated displays.
These are entry/cinematic/effect samples, not complete mission walkthroughs.
User saves were not used or modified; progression stayed in the isolated fixture.

Session5 continued from Mall City Courtyard through the campaign ending and
credits using native Skip level between samples. It added40 programs; all40
were logged runtime compiles. The 3043.636-second session exited0, with87 disk
hits and40 misses/writes. It recorded40 slow main-draw pipeline creations.
Full route details are in `analysis/launcher/shader-deep-live/session5-route.txt`.
Coverage includes later mall/apartment, sewer/jetpack, greenhouse/garden,
Pepper Hotel/Spyder, sprawl, Precrime pool, Dreamweaver, moving subway, Mosely,
Okawa, waste/factory, final Nikki and ending scenes. Many missions were entry
samples only; interiors, complete boss phases and all weapon combinations were
not traversed. Completion/unlock screens were reached using skips, and are not
evidence of a full gameplay playthrough. Capture I/O was enabled throughout.

Current helper SHA256:
`3fd5be954868de6d5a8f272ccbe048fa29f59c8ca13a83d534a0108149b81356`.
Session5 process, route, raw runtime and installation logs are retained under
`analysis/launcher/shader-deep-live/session5-*`; previous136 catalog/audit are
preserved as `shader-prep-catalog-before-session5.json` and
`shader-deep-audit-before-session5.json`.
Session4 process, route, raw runtime log and installation log are retained under
`analysis/launcher/shader-deep-live/session4-*`. Earlier audit/catalog snapshots
are retained as `shader-deep-audit-before-session4.json` and
`shader-prep-catalog-before-session4.json`.

Evidence under `analysis/launcher/`:

- `shader-session5-build.log`, `shader-session5-validation.log` (current176)
- `shader-session4-build.log`, `shader-session4-validation.log` (previous136)
- `shader-deep-final-build.log`, `shader-deep-final-validation.log` (previous100)
- `shader-preparation-final.json`, `shader-prep-catalog.json`
- `shader-deep-final-audit.json`, reproduced by `audit-shader-deep-capture.py`
- `shader-deep-cache-tests.log`: production cache/capture tests
- `shader-deep-gpu-tests.log`: hardware and WARP AO prepare/render tests
- `shader-deep-runtime-build.log`: successful scripts/build.ps1 build

## Runtime changes

`sdk/runtime/gpu/d3d12.cpp` captures exact source/entry/profile after an
in-memory miss but before disk lookup when XBE_SHADER_CAPTURE_DIR is set.
It preserves disk-hit sources, validates filename components, limits source
size, hashes exact bytes, and uses temporary-file/no-overwrite publication.
Capture failure falls back to rendering without changing shader behavior.

`gpu/gtao.h/.cpp` adds Prepare to build shared compute and format/sample
composite pipelines without scene resources or draws. Startup prepares BGRA8
and RGBA8 AO pipelines at the current sample count when AO is enabled. Runtime
fallback remains for other formats. Device/settings reset can require rebuilding.

`tools/build_shader_prep.py` imports validated whole-session captures as well as
the previous sources. Tests exercise actual cache extraction and actual GPU AO
preparation, including repeat-prepare reuse and invalid inputs.

## Live Windows sessions

Isolated directory: `analysis/launcher/r4-live/Minority Report Everybody Runs -
Precog Edition/GameData`. Captures: `analysis/shader-programs/deep-session1`.
Candidate native identity is frozen in `shader-deep-live/identity.json`:

- EXE: ff223009b8e0d3aa7fe541a837c4fa5be3f5b39bde7a0011cf1dfe11292029a6
- DLL: e3b4802e132cbe2a7d00e1d2162465d4056686e7f5d28ee9efcd7cbae3cc5a65
- Final helper: 194cbf27f803749396f255faaecdc9b4d29633a2fdcc47009273d231a500dac3

Session 1: 52 cache hits, zero compiler misses; 32 reported main-draw PSO
creations exceeded 2 ms. No recorded clean exit; part of this session continued
after an interrupted turn. Do not treat it as fully observed acceptance.

Session 2: menus and isolated unlock-all-levels testing. The native Level Warp
page was blank; selection crashed with C0000005/read 100000000, guest 00000000.
Preserved `session2-warp-failure.log`; no repeated warp attempts. This blocked
the intended campaign sampling route. It is not attributed to shader prep.

Session 3 (PID36036): normal Continue, mission opening cutscene, first mission
combat in the glass-walled room, objective Capture Andre Serena. AO logged
applied=1. 55 cache hits and **four compiler misses**, all successful VS programs:

| Runtime source key | Compile ms |
| --- | ---: |
| 71485E5A0C8AA2CD | 88.076 |
| 5BE1D365D9B065B0 | 88.489 |
| 6871FB79A4880739 | 13.879 |
| 0F567E48FD3B97A9 | 9.567 |

All four now belong to the validated 100-program helper. Six main-draw pipeline
creations exceeded 2 ms; worst was 28.018 ms. AO startup preparation completed
two formats in 3.153 ms. That is one warm-driver observation, not a universal
cost. Combat/death/restart visuals were seen. Escape/Return taps did not reliably
open pause during combat, so no later-level transition is claimed. Alt-F4 ended
the isolated game cleanly at 340.199 seconds, Exit (0).

Logs are frozen as `shader-deep-live/session{1,3}-runtime.log` and
`session2-warp-failure.log`. Existing user saves and original assets were untouched.
Collection I/O was enabled; these are coverage runs, not matched frame-tail
benchmarks. No new audio or Linux/Proton acceptance is claimed.

## Pipeline coverage inventory

| Active family | Shader preparation | Driver pipeline preparation |
| --- | --- | --- |
| Dynamic guest vertex/pixel shaders | 153 captured programs in union; unseen variants remain possible | Main EnsurePipeline creates PSOs on demand; keyed by input layout, blend/depth/raster state, target format, samples, topology and shader identity |
| Depth copy | Production VS/PS embedded | Lazy EnsureDepthCopyPipeline, sample-dependent |
| Blit/movie/presentation | Production VS/PS embedded | Lazy EnsureBlitPipeline, format/over/sample-dependent |
| Pass/depth MS resolve | Production VS/PS and resolve entry embedded | Lazy EnsurePassPipeline, source/entry/format/blend/sample-dependent |
| Outline | Production VS/PS for 1/2/4 samples embedded | Lazy EnsureDrawOutlinePipeline, target format/sample-dependent |
| Masked clear | Production VS/PS embedded | Lazy EnsureClearPipeline, format/write-mask/sample-dependent |
| Point expansion | Production GS embedded | Part of the main draw PSO |
| AO | Seven production programs embedded | Five compute PSOs plus common composite formats prepared at startup; fallback and resets remain |
| ImGui DX12 UI | Two shaders compile directly inside the dependency; outside runtime cache/helper | Own PSO created with device objects; first NewFrame/after invalidation |

The ImGui path was found in the actual dependency at
`out/build/release/_deps/imgui-src/backends/imgui_impl_dx12.cpp` (D3DCompile at
588/620, pipeline at 670). Do not add its sources to the helper and claim a gain
without connecting its consumer to that cache. It normally runs before gameplay,
but runtime invalidation can recreate device objects.

## Remaining work and release boundary

Shader bytecode reuse does not eliminate driver PSO creation. Main PSOs need
exact, versioned, validated recipes and bytecode available before their first
draw to move that work earlier. Current captured HLSL is insufficient to rebuild
all render-state combinations. No persistent PSO cache or install-time GPU
pipeline preparation is implemented by this candidate. Never ship a driver blob
as if it were portable across adapters/drivers.

Next useful work: continue the isolated profile from the outdoor mall plaza,
collect later campaign/weapon/effect variants, record exact main PSO recipes, then measure a
matched cold/warm route with capture disabled. Texture streaming/upload, scene
initialization and synchronization remain separate possible stalls. Interval FPS
averages cannot establish zero stutter.

r7 ZIPs still contain the earlier 50-program helper and r6 native runtime.
This 176-program/AO-startup candidate has **not** been repackaged or published.
HD remains separate. Do not reuse the r6 build receipt for this candidate.
