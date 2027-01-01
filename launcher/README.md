# Minority Report Everybody Runs: Precog Edition launcher

Current clean-install ZIPs are revision r6, including AO depth-format compatibility.
AO is user-confirmed working; every-level and Linux live checks remain pending.
Windows shows INSTALL GAME until
source validation and shader setup finish inside the launcher. If top-level
assets is empty, Install opens an ISO picker, verifies and copies the selected
ISO without overwriting a source already present. Cancellation removes only its
temporary copy. Successful setup changes the button to PLAY GAME. The optional
HD pack is separate; the in-game HD texture checkbox is disabled when absent.
Successful program updates remove verified old copies and staging; failures keep
recovery evidence and unknown/modified files are preserved. No releases have
been published. Linux uses the native installation path through Proton and is
not live verified. Earlier private-playable descriptions below are historical.

The clean playable folder is `playable/Minority Report Everybody Runs - Precog Edition`. Both Windows entry EXEs sit beside `GameData` and the top-level `assets` folder. Put an owned ISO in `assets/`, or use extracted `default.xbe` and its companion folders there. This private copy already has extracted files. Move the whole folder together. Windows needs no Python, browser or network connection to play. Linux uses the separate shell wrapper and Python 3.9+ with Proton.

Home includes Check for Updates. Options remains HD installation only. Shader preparation belongs to the native game installation screen, alongside game-code preparation, for all launch routes including Steam/Proton. A successful installation receipt binds the helper/catalogue and loaded compiler; normal launches skip preparation until either identity changes. There is no separate shader preparation button. The helper uses the runtime's exact compiler-identity, cache-key, bytecode-validation and atomic-cache functions. Its 27 captured shaders are pinned by source digest; missing/corrupt inputs fail setup, and cache entries are read back after compilation. New variants and driver pipelines can still compile during play; this is not full-campaign coverage.

Standalone updates use [GitLab Releases](https://gitlab.com/linkssy4/minority-report-everybody-runs-precog-edition/-/releases). Windows patches require a published release with a compatible delta descriptor and a verified EXE/DLL manifest. Link both the descriptor and the patch ZIP from the same full assets commit under `/-/raw/<commit>/v<version>/`. The launcher checks sizes and SHA-256 hashes. The helper waits for the launcher to exit, prevents concurrent game launches and HD installation, backs up changed files and rolls back failed installations. Original assets, saves, settings, HD textures and caches stay in place. If only the full Windows ZIP is available, the launcher offers its GitLab release page. The native Linux launcher opens the release page for manual AppImage replacement.

`tools/prepare_release_update.py manifest` requires a receipt matching the shipped native binaries and retained build/startup logs. `delta` compares a prior manifest and writes only changed program files plus the new ledger. Both commands are local only. See `docs/RELEASES.md` for the release contract.

The native WPF/.NET Framework shell follows Darkwatch's embedded-XAML build and Urban Chaos's separate launcher/game working-directory model. The skin uses the game's blue glass, silver framing, white lettering and yellow menu selection. Slow ring rotation, a scanner sweep and a pulsing indicator run while open; motion respects Windows client-area animation preference at startup and pauses when minimized. Keyboard focus remains visible, Escape returns from Help, and the top strip supports dragging. Minimize/Close and standard Alt+F4 remain available.

Play uses the exact installed game executable with its directory as working directory. The two entry points serialize launch with HD installation, refuse a second MinorityReport process, and report missing files. Closing the launcher does not close the game. Save Files opens the existing `hdd`; Game Folder opens `GameData`. Options contains only the HD ZIP installer. It validates paths, title inventory, DDS headers, declared lengths and SHA-256 checksums, stages privately, checks the game is closed, preserves unrelated texture files and the rebuilt menu font, then swaps the replacement directory with a retained backup. Cancellation before activation leaves current textures intact; failed activation restores them, and a journal recovers an interrupted directory swap on the next launch. Settings and saves are never replaced by the texture installer. This is not a disc importer or release updater.

The portable copy includes original extracted assets, the current HD textures, initial saves/settings, recovery compiler and Visual C++ runtime DLLs. Subsequent saves in the portable folder are independent of the development build. Requires 64-bit Windows 10/11 with .NET Framework 4.8 and a compatible Direct3D 12 GPU/driver. Source-copy hashes are recorded in `GameData/portable-manifest.json`; development evidence remains under `analysis/launcher`. Do not redistribute the private game assets/generated code.

Build through `scripts/build.ps1 -LauncherOnly`; full `scripts/build.ps1` also builds the launcher. Tests: `scripts/build-launcher.ps1 -BuildDirectory analysis/launcher/tests -Test`. The launcher-only build does not rebuild or replace game binaries, textures, settings or saves.

## Artwork provenance

Original Xbox front cover: [LaunchBox cover entry](https://gamesdb.launchbox-app.com/games/images/7711-minority-report-everybody-runs), image `b99699f6-abd9-437a-848c-ec73836e0d30.jpg`; preserved as `assets/original-cover.jpg`.

Built-in image generation edited the title to retain MINORITY REPORT / EVERYBODY RUNS and add PRECOG EDITION. A second requested edit removed Xbox/NTSC, Activision and ESRB Teen marks and filled their areas with matching blue background, retaining the portrait composition and title. Final asset: `assets/precog-cover-clean.png`. The original and first edit are preserved. This is edited cover artwork, not a claim of pixel-identical preservation or an additional restored game texture.

Jobs and evidence: `analysis/launcher/cover-job.json`, `cover-clean-job.json`, `verification.json`, build/test logs. Generated originals remain in the Codex generated-images directory. No cover was installed as an in-game texture or added to restoration counts.

The shared shield icon was generated from the restored in-game Precrime badge, preserving the silver rim, eight stars, navy center and three-prong mark, with no lettering. `assets/precrime-icon.png` is the transparent source; `tools/prepare_launcher_icon.py` encodes seven ICO sizes. `launcher/game-icon.rc.in` embeds it at native resource 1, which the existing game/splash window classes load. Both front-door EXEs and the WPF window embed the same icon. No runtime graphics hook is needed.
# Live settings and Linux setup (r5)

Graphics apply on Save Settings without restarting. Windows live checks cover
active4x MSAA, font switching both ways and window mode changes.
The Linux entry opens a native Python/Tk installation window for ISO selection,
copying and shader preparation, then Play. Steam/Proton runs the game/compiler;
Linux live testing remains pending. See linux/README-LINUX.txt for prerequisites.

