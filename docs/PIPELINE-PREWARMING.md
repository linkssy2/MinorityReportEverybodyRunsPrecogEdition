# Pipeline prewarming

The installer prepares the captured shader-source catalogue. At game startup,
the D3D12 renderer also creates graphics pipeline objects from the optional
`GameData/pipeline-recipes/*.pso` catalogue. These are separate operations:
pipeline objects belong to the running process, so startup repeats this step.

The current local candidate contains 65 recipes captured from menus and the
level-2 opening, stairs and first-robot encounter. All seven missing states
identified by the preceding comparison are included. This is not exhaustive
campaign coverage. Four shader misses in the earlier level-1-to-2 campaign
trace have not yet been reproduced and captured.

Captured multisample passes adapt to the active 1x, 2x or 4x setting; captured
single-sample passes retain their sample count. Missing, invalid or incompatible
recipes fall back to normal pipeline creation. A failed recipe does not prevent
a later real draw from retrying. No capture files are written in ordinary play.

Release builds compile out routine logs, performance probes and capture controls.
They retain bounded error reporting, ordinary FPS display, bytecode caching and
pipeline prewarming. `scripts/build.ps1` selects this profile by default.
For development, build with `scripts/build.ps1 -Diagnostics`, then set
`XBE_PIPELINE_CAPTURE_DIR` to an isolated writable folder.
Only successful graphics pipeline creation writes recipes. Keep captures and
original game inputs private. Validate the format/checksum and replay acceptance
before placing a catalogue beside the build executable. Package verification
binds every recipe hash to the tested runtime receipt. Maintained-source archives
contain the implementation and tests, not private gameplay captures.

Validation: production codec corruption/recovery tests and D3D12 WARP tests
exercise sample adaptation, cache reuse and failed-recipe retry. Windows live
HD opening checks passed; Linux/Proton gameplay is not verified by those tests.
