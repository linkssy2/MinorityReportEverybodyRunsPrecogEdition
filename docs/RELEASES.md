# Precog Edition 0.1.2

Windows release with experimental Linux-Proton support.

> **Updating from 0.1.1? Download the full package.** The old launcher's
> **Check for Updates cannot install 0.1.2** because its updater rejects the new
> pipeline/integration files. Close the game and launcher, then merge the matching
> Windows ZIP or Linux-Proton archive into your existing installation, replacing
> program files. Keep your ISO, saves, settings, HD textures and caches.
> **Do not delete the existing installation or nest the new folder inside it.**
> Setup may prepare missing/changed shaders, but reuses your retained ISO.

## Changes

- Fixes high-FPS ledge hanging/shimmy and Precrime rifle aiming readiness. Both fixes were confirmed by the tester.
- Removes temporary ledge probes and rejected movement experiments from maintained source.
- Includes queued menu-overlay state handling to address menu flicker.

- Removes the remaining hard-drive page when Load Game has no saves. Shows a native “No saved games found” notice with Back.
- Includes CACAO ambient occlusion, texture lifetime fixes and persistent-ragdoll event handling changes from the current test build.
- Prewarms 65 captured pipeline recipes at game startup. Installation prepares 184 shader programs; compatible cached shaders are reused.
- Keeps normal runtime tracing disabled. Windows launcher Options now offers an off-by-default local diagnostic report. Linux setup offers a bounded launch report. Neither uploads anything.
- Adds RecompLauncher setup, Play, graphics settings and stable save/backup paths. Managed updates preserve the ISO, saves, settings, installed HD textures and caches.

## Downloads

- Windows-x64.zip: standalone Windows package, with Play and Launcher EXEs.
- Linux-Proton.tar.gz: native Python/Tk setup; the game runs through Proton. This is not a native Linux game.
- Source.zip: maintained source, with no original or generated game code. See docs/RECOMPLAUNCHER.md to stage the pinned embedded Python when packaging from source.

No original game assets, personal saves/settings, installed HD pack or machine caches are included. Supply your supported original Xbox ISO.

## Clean installation

Windows: extract the whole ZIP, open Precog Edition Launcher.exe, choose Install Game and select your ISO. Installation copies it into the top-level assets folder and prepares shaders. Then select Play Game.

Linux: extract the whole tar.gz into a writable folder. Install Steam, a compatible Proton, Python 3.9+ and Tk. Run `sh "Play Precog Edition.sh"`; select the runtime if needed, then Install Game and your ISO. See GameData/linux/README.txt for the Steam shortcut alternative and prerequisites.

RecompLauncher: use the package integration and Easy Setup. Managed data lives under RECOMPLAUNCHER_DATA; it is separate from a standalone installation. Play waits for the game to exit, allowing external save backups. The optional HD pack belongs under the managed GameData/textures folder.

## Updating from 0.1.1

See `GameData/README.txt` in either platform package for the full upgrade checklist.

Close the game and launcher. Back up saves/settings, then merge the entire matching platform archive over the existing installation. Preserve assets, .proton, GameData/hdd, GameData/settings.toml, GameData/textures and GameData/cache. Run setup again if requested; it reuses the retained ISO and compatible shader caches.

The old standalone updater rejects the new pipeline/integration files. This transition therefore uses the full package; no incompatible incremental update is offered. RecompLauncher manages its package updates; run Easy Setup again afterward. It replaces changed program files and removes verified obsolete program files without stacking complete versions.

## Optional HD textures

The pack is unchanged and is not uploaded again. Existing users keep their installed pack. New users can use the [existing HD download and joining instructions](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/blob/main/docs/HD-DOWNLOAD.md).

## Verification and limits

The quiet Windows runtime was rebuilt after removing probes, reached the main menu and exited normally. No runtime tracing or capture files appeared despite trace environment variables. Bounded error reporting remains; optional diagnostics are off by default. Ledge and native firearm-helper tests pass from 60 to 5000 simulated FPS. Launcher, updater rollback/cleanup, Linux setup and managed integration tests pass.

Both platform archives passed clean extraction and 0.1.1 full-package overlay checks, including every program hash and protected ISO/save/settings/HD/cache fixtures. The packaged Windows shader helper compiled all 184 programs cold and reused all 184 warm. Linux checks are Windows-hosted file/adapter checks, not live Linux gameplay.

Smoke looked clear in the tester's latest observation; this is not a claim of exhaustive smoke verification. Other weapons were not individually tested live.

Still unverified: live Linux/Steam Deck gameplay, external RecompLauncher UI/settings/backup acceptance, the exact reported train encounter and full-campaign performance. Zero stutter is not claimed. Review local diagnostic reports before sharing them.
