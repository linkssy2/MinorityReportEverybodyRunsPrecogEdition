# Minority Report Everybody Runs: Precog Edition

**The original Xbox adventure, recompiled for PC with modern controls, graphics options, and an optional HD texture pack.**

Powered by **[XboxXBERecomp, created by TGP482](https://github.com/TGP482/XboxXBERecomp)**—the recompiler and runtime that make this port possible.

![Over-the-shoulder gunplay in Precog Edition](docs/images/shoulder-camera.jpg)

[Features](#whats-new-on-pc) · [Installation](#installation) · [HD textures](#optional-hd-textures) · [Controls](#controls) · [Credits](#credits)

## About the game

*Minority Report: Everybody Runs* is a 2002 action game developed by **Treyarch** and published by **Activision**. Play as Precrime officer John Anderton, fighting to clear his name through hand-to-hand combat, futuristic weapons, and jetpack sequences. [Original release announcement](https://investor.activision.com/news-releases/news-release-details/everybody-runsto-retail-release-activisions-minority-report).

Precog Edition is an unofficial PC adaptation of the **Xbox version**, built using static recompilation through XboxXBERecomp. It brings the original game to a native Windows x64 runtime with Direct3D 12 rendering, alongside optional changes designed for PC play. The campaign and game content come from your own supported Xbox disc image.

> **Bring your own game.** Build downloads contain no original game assets, ISO, saves, or HD pack. You need your own supported **USA Xbox ISO**. This is an unofficial project, not affiliated with the original developers or publishers.

## What's new on PC

| Area | Precog Edition additions |
| --- | --- |
| Camera | Optional over-the-shoulder controls, direct mouse look, camera-relative movement, and shoulder switching. Close-camera collision safeguards and player fading help with obstructions. |
| Combat | Crosshair-based firearm aiming, rebindable keyboard/mouse controls, a weapon wheel, explicit melee lock-on, and magazine/reload behavior in shoulder mode. |
| Display | Windowed/borderless options, resolution and aspect-ratio selection, widescreen menus, render scaling, and adjustable gameplay view width. |
| Graphics | MSAA, anisotropic filtering, ambient occlusion, optional persistent ragdolls/physics, and an FPS/frame-time display. |
| Frame rate | 60, 90, 120, 144, 165, or 240 FPS targets, plus Unlimited and V-sync. Actual performance depends on hardware and settings. |
| Menus | Mouse navigation, PC settings pages, movie/credits skipping, and direct save-slot selection using local PC storage. |
| Controllers | SDL-based Xbox, PlayStation, and Switch controller support with matching prompts. Physical device coverage is still being tested. |
| Setup | Portable launcher with ISO selection and shader preparation during installation. |
| Artwork | Separate optional HD texture pack, including rebuilt menu lettering. Restoration is ongoing. |

Over-the-shoulder controls and persistent physics are optional. Turn shoulder controls off to restore the original camera and movement style. Select **Save Settings** to apply graphics changes without relaunching. Speaker-layout changes still require a restart.

### Graphics settings

![Graphics settings: display mode, resolution, aspect ratio and frame-rate controls](docs/images/graphics-settings.png)

Open **Options → Graphics** from the main or pause menu. Start with the default 60 FPS target, then adjust quality and frame rate for your system. V-sync can cap presentation at your display refresh rate, even with Unlimited selected.

## Installation

**Updating from 0.1.1 to 0.1.2 requires the full platform download. The old launcher cannot install this update automatically.** Close the game and launcher, then merge the new package into your existing folder. Keep your ISO, saves, settings, HD textures and caches. [Read the upgrade checklist](docs/UPDATING.txt) before updating.

### Choose a package

| Package | Purpose |
| --- | --- |
| **Windows-x64 ZIP** | Windows game and launcher. |
| **Linux-Proton tar.gz** | Experimental native Linux setup window; gameplay and shader compilation use Proton. |
| **HD-Textures ZIP (three parts)** | Optional artwork replacements; download all three parts and join before installation. |
| **Source ZIP** | Development files; not a ready-to-play download. |

**[Download Precog Edition 0.1.2](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases/tag/v0.1.2)** — Windows ZIP, experimental Linux-Proton tar.gz, source ZIP, and optional HD texture pack.

### Windows

1. Extract the **entire Windows-x64 ZIP** into a writable folder. Do not run it inside the ZIP.
2. Open **Precog Edition Launcher.exe** and select **INSTALL GAME**.
3. If your ISO is not in the top-level **assets** folder, select it in the file picker. Setup validates and copies it there.
4. Let installation finish, including shader preparation. The button changes to **PLAY GAME** when setup succeeds.
5. Select **PLAY GAME**, then configure graphics and controls in the game's **Options** menu.

Keep the ISO in **assets**: the game reads it during play. **Play Precog Edition.exe** opens setup if needed, or starts an installed game directly. Keep both EXEs, **assets**, and **GameData** together when moving the installation.

You need 64-bit Windows, a Direct3D 12-capable GPU with suitable drivers, and .NET Framework 4.8 for the Windows launcher. Hardware minimums have not yet been established through broad testing.

<details>
<summary>Supported disc revision</summary>

Setup validates the original game's `default.xbe` against SHA-1:

```text
3ebd5be4c69767b9c3e690d0483faca4d5efa36f
```

Other regions, revisions, and modified executables are not currently supported. Renaming a different ISO does not make it compatible.

</details>

### Linux / Proton — experimental

**Version 0.1.0 shader-installation fix:** apply the small [shader compiler repair](docs/STEAM-DECK-SHADER-FIX.md) before installing on Steam Deck/Proton. Your ISO, saves, and HD pack stay in place.

1. Extract the **Linux-Proton tar.gz** into a writable folder.
2. Install Python 3.9 or newer with Tk, Steam, a compatible Proton version, and working Vulkan drivers.
3. Run `sh "Play Precog Edition.sh"` from the extracted folder.
4. Select **INSTALL GAME**, choose your supported ISO if prompted, and let shader preparation finish. Use **STEAM / PROTON LOCATION** if automatic detection fails.
5. Select **PLAY GAME** after setup succeeds.

The setup window is native Python/Tk; **the game is not a native Linux executable**. No root access is required for setup. Linux gameplay, audio, and launcher appearance remain unverified. See [Linux setup and Steam fallback instructions](launcher/linux/README-LINUX.txt).

## Optional HD textures

![Gameplay showcasing the optional texture restoration](docs/images/hd-textures.jpg)

The HD pack is separate and is not required to play. It includes the current restoration and rebuilt menu font; **not every texture has been restored**. These user-supplied development screenshots show the project in action, not before/after comparisons.

**Download:** GitHub serves the HD ZIP as three numbered parts (`.zip.001`, `.zip.002`, `.zip.003`). Download all three into the same folder, then follow [Joining the HD pack](docs/HD-DOWNLOAD.md). The joined ZIP is byte-identical to the verified pack.

**Windows:** close the game, open **Launcher → Options → Install HD Textures**, and choose the HD ZIP. The in-game HD checkbox stays disabled until a pack is installed.

**Linux:** with the game closed, extract the pack's **textures** folder into **GameData**, giving `GameData/textures/replacement`. Back up an existing replacement folder before replacing it.

## Controls

Change bindings in **Options → Controls**. Common keyboard/mouse defaults:

| Input | Action |
| --- | --- |
| WASD / mouse | Move / look |
| Space | Jump |
| Left mouse | Punch or fire |
| Right mouse | Block; hold to aim with an armed shoulder-mode gun |
| V / E / Ctrl | Kick / grab / crouch |
| Caps Lock / R | Draw or holster / reload in shoulder mode |
| Hold Tab | Weapon wheel; release to equip, right-click to cancel |
| Mouse wheel | Previous/next weapon |
| Shift / F | Run in shoulder mode / cycle shoulder views |
| Middle mouse | Toggle melee lock-on in shoulder mode |
| Escape | Pause/resume |

Enable **Over-the-shoulder controls** in Controls for the optional PC camera. Jetpack mouse inversion is separate from controller inversion; mouse up flies up by default. Existing custom bindings are preserved, so your setup may differ.

## Saves, updates, and troubleshooting

- **Saves:** `GameData/hdd`. **Settings:** `GameData/settings.toml`. Back these up before moving between test builds.
- **Portability:** move the whole installation folder, including its ISO and saves.
- **Updates:** the launcher includes **Check for Updates**. Compatible verified update packages replace changed program files while preserving the ISO, saves, settings, and HD pack. Successful updates clean up verified old program copies; failures retain recovery files. For 0.1.1 to 0.1.2, use the full-package upgrade in the release notes; no automatic delta is offered for this transition.
- **Shader preparation:** installation currently prepares 176 known programs. New shader variants and GPU pipelines can still compile during play; preparation reduces known compilation work but does not guarantee zero stutter.
- **Missing mouse input:** check Controls and use **F1** to release/capture gameplay keyboard and mouse input.
- **Reporting problems:** include the build revision, level/menu, reproduction steps, hardware, and a screenshot or short clip. Logs are in `GameData/logs`. Do not attach your ISO or game assets.

### Current testing limits

This is a work in progress. Windows save selection has been checked in a 60 FPS capture, including Cancel/Back. Special-menu mouse controls have focused live checks. Linux/Proton gameplay, broad physical controller coverage, high-frame-rate gameplay/audio, and live jetpack inversion acceptance remain incomplete. HD restoration is ongoing; full campaign shader coverage and completely stutter-free play are not claimed.

## Credits

- **[TGP482](https://github.com/TGP482)** — creator of **[XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp)**, the underlying recompiler and runtime. Precog Edition builds on this work. [SDK license](sdk/LICENSE).
- **Treyarch and Activision** — original Xbox game development and publishing. Credit also belongs to the artists, programmers, designers, performers, and all other contributors listed in the game's credits.
- **Fox Interactive / Twentieth Century Fox and DreamWorks** — original licensed property and production credits. Original names, artwork, and trademarks belong to their respective owners.
- **[Zydis](https://github.com/zyantific/zydis), [toml++](https://github.com/marzer/tomlplusplus), [Dear ImGui](https://github.com/ocornut/imgui), [SDL](https://github.com/libsdl-org/SDL), and [LLVM](https://llvm.org/)** — decoding, configuration, interface, input, and compilation dependencies.
- **[AMD FidelityFX CACAO](https://github.com/GPUOpen-Effects/FidelityFX-CACAO)** — ambient-occlusion technology, based on Intel ASSAO. [Included license](sdk/runtime/gpu/cacao/LICENSE.txt).
- **[XenonRecomp](https://github.com/hedge-dev/XenonRecomp), [xemu](https://github.com/xemu-project/xemu), and [Cxbx-Reloaded](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded)** — acknowledged upstream inspiration and reference projects. See [XboxXBERecomp credits](sdk/README.md#credits).

Third-party components retain their own licenses. This page does not grant rights to redistribute original game content. Developers should follow [AGENTS.md](AGENTS.md) and build through `scripts/build.ps1`; original assets and generated game code stay private.

