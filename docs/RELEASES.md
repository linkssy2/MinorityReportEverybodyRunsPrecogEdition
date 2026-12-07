# Precog Edition 0.1.1

## Changes

- Includes the signed Windows SDK shader compiler with both Windows and Linux-Proton builds, avoiding Wine HLSL parser and unsupported AO-shader compilation failures.
- Uses standard HLSL infinity constants in runtime and prepared shaders; preserves the original infinity behavior.
- Shader failures now name the failing source, entry point and profile.
- Version manifests identify 0.1.1; HD textures remain a separate unchanged download.

## Packages and installation

Windows: extract the full Windows-x64 ZIP, open Precog Edition Launcher.exe, select INSTALL GAME, choose your supported USA Xbox ISO and finish shader preparation.
Linux/Steam Deck: extract Linux-Proton.tar.gz and follow GameData/linux/README.txt. Setup is Python/Tk; the game and shader compiler run through Proton. Steam Deck hardware gameplay remains unverified.

No ISO, original game assets, saves, settings, HD textures or machine caches are included in either build. The source ZIP excludes original and generated game code. Supply your own supported disc image.

For an existing 0.1.0 installation, back up saves/settings, close the game and launcher, and merge the new platform package over the existing installation. Do not replace or delete assets, GameData/hdd, GameData/settings.toml, or GameData/textures. Rerun setup if requested. No additional ISO preparation is needed for an intact installation. The 0.1.0 updater cannot admit the newly added compiler DLL; use this full-package upgrade for this transition.

The optional HD pack is unchanged and is **not re-uploaded with 0.1.1**. If it is already installed, keep it; no download or reinstall is needed. New users can download the existing 0.1.0 pack:

- [HD pack — part 1](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases/download/v0.1.0/Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.001)
- [HD pack — part 2](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases/download/v0.1.0/Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.002)
- [HD pack — part 3](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases/download/v0.1.0/Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.003)

Download all three parts and follow the [joining and installation instructions](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/blob/main/docs/HD-DOWNLOAD.md). Restoration remains incomplete.

## Verification and limits

The updated Windows runtime reached title/main menu in an isolated startup session and closed with Exit 0. Windows helper and Wine 11 checks cover all 176 shader programs, warm cache and installation receipts. Windows regression checks cover invalid sources, corrupt caches, failure recovery, shader bytecode equivalence, and launcher/updater behavior. Archive checks are recorded alongside the packages.

Not claimed: Steam Deck/Proton gameplay acceptance, full campaign verification, all controller hardware, zero stutter, or a clean source rebuild.
