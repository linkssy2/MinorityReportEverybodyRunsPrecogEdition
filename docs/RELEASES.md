# Precog Edition 0.1.0

An unofficial PC adaptation of the original Xbox version of *Minority Report: Everybody Runs*, powered by **XboxXBERecomp by TGP482**.

## Highlights

- Optional over-the-shoulder camera, direct mouse aiming, weapon wheel, and rebindable PC controls.
- In-game display/quality settings, ambient occlusion, selectable frame-rate targets, and optional persistent physics.
- Mouse-friendly menus, movie/credits skipping, and direct save-slot selection.
- Portable Windows launcher with ISO selection and installation shader preparation.
- Separate optional HD textures and rebuilt menu lettering.

## Getting started

Download and fully extract the Windows-x64 ZIP. Open **Precog Edition Launcher.exe → INSTALL GAME**, select your supported USA Xbox ISO, and let installation and shader preparation finish. Then select **PLAY GAME**.

The ISO stays in the top-level **assets** folder. Original game assets are not included. The HD pack is a separate optional download, installed through **Launcher → Options → Install HD Textures** with the game closed.

The Linux-Proton tar.gz is experimental: run `sh "Play Precog Edition.sh"` with Python/Tk, Steam, and Proton installed. The setup window is native Linux; the game and shader compiler use Proton. Source downloads are for development, not direct play.

## Candidate checks

The packaged runtime passed archive/content/hash checks, updater tests, Linux installation-logic tests, and packaged preparation of 176 shader programs. Windows save selection was checked in a 60 FPS recording: Checking transitions directly to Select Slot, with Cancel and Back working.

Linux gameplay, broad physical controller coverage, high-FPS gameplay/audio, and live jetpack inversion testing remain incomplete. HD restoration and shader coverage remain ongoing. No zero-stutter guarantee.

## Downloads

- **Windows-x64.zip:** Windows game and launcher. Supply your own supported USA Xbox ISO.
- **Linux-Proton.tar.gz:** experimental Linux installer and Proton runtime. Steam Deck is intended through Proton, but untested on hardware. This is not a native Linux game port.
- **Source.zip:** maintained source and dependencies; no original game data or generated game code. Clean source rebuild remains unverified.
- **HD-Textures.zip.001 / .002 / .003:** download **all three** and [join them](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/blob/main/docs/HD-DOWNLOAD.md) before installing. Separate and optional.
- **SHA256SUMS.txt:** checksums for downloadable files and the assembled HD ZIP.

The archive layout, hashes, platform contents, and full HD ZIP CRC passed validation. The build packages exclude original game assets, ISO, saves, personal settings and HD replacements.
