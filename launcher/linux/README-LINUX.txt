Minority Report Everybody Runs: Precog Edition
Experimental Linux / Proton package

Native Linux installation window:
Run `sh "Play Precog Edition.sh"`. Python 3.9+ and its Tk package are required.
The window offers INSTALL GAME when setup is incomplete. With no source in
top-level assets, select your owned Xbox ISO in the file picker; it is validated
and copied with progress, without overwriting an existing source. Shader setup
then runs through the selected Proton in this package's .proton prefix. The
button becomes PLAY GAME only after successful preparation. Cancel/error keeps
setup retryable. No root access, system installation or Windows WPF is needed.
Use STEAM / PROTON LOCATION if automatic detection fails. Install Steam and a
compatible Proton separately; this launcher does not download them. Launching
through Steam remains available if the direct Proton invocation needs the
Steam runtime container. Linux/Proton execution is still unverified locally.
The installer is native Python/Tk; the game and shader compiler remain Windows
binaries running under Proton. The HD pack stays a separate ZIP.

This is the Windows x64 runtime through Proton, not a native Linux port.
Linux gameplay, audio and launcher appearance have NOT been verified.
Includes the Windows runtime and both Windows EXEs. Supply your own game ISO.
No original game data, saves, personal settings or HD textures are included.

Recommended Steam setup (also Steam Deck Desktop Mode):
1. Extract the ENTIRE tar.gz archive into a writable folder. Keep GameData and assets beside
   both EXEs. Put your supported Xbox ISO (.iso) in the top-level assets folder.
   Keep the ISO there: the game reads it directly during play and updates.
2. Add GameData/MinorityReport.exe as a Non-Steam Game.
3. Set Start In to that GameData folder, quoting the path if it contains spaces.
4. In Compatibility, select an installed Proton compatibility tool.
5. Launch through that shortcut. Working Vulkan drivers are required for D3D12
   translation. Steam/Proton and graphics drivers are host prerequisites, not bundled.

Use the native game EXE for Proton, avoiding the managed Windows front doors.
The animated Windows launcher uses WPF/.NET Framework 4.8 and is not assumed to
work in a default Proton prefix. Configure graphics and controls in the game.
The optional HD-Textures ZIP is separate. With the game closed, extract its
textures folder into GameData (result: GameData/textures/replacement).
Back up any existing replacement folder first. The Windows launcher also offers
Options > Install HD Textures. The game can play without the optional pack.

Advanced wrapper:
  sh "Play Precog Edition.sh"
  PRECOG_PROTON="/path/to/Proton/proton" sh "Play Precog Edition.sh"
  PRECOG_STEAM="/path/to/Steam" PRECOG_PROTON="/path/to/Proton/proton" sh "Play Precog Edition.sh"

The wrapper needs Python 3, discovers the main Steam library, and stores its
Proton prefix in .proton beside GameData. It does not set up the Steam Linux
Runtime container; prefer the Steam shortcut if direct invocation fails.
Never run multiple copies of the game or install textures while it is running.

Installation and updates (Python 3.9 or newer):
  sh "Play Precog Edition.sh" --update
The game's installation screen prepares captured shaders once, including when
launched through Steam. Successful installation records the helper/catalogue and
compiler identity; normal launches skip preparation. A changed helper or compiler
requires installation completion again. New shader variants and GPU pipelines
can still compile during play. No separate shader-preparation button is needed.
Updates accept only compatible release manifests with matching verified game
binary hashes and download changed program files only. Successful updates clear
verified old program copies and staging. Failed updates retain recovery evidence;
modified or unexpected files are preserved.
Close all game copies before updating, including Steam-launched copies.
This candidate is not published. Linux/Proton live acceptance remains unverified.
For the 0.1.1 to 0.1.2 transition, close the game and merge this whole package
over the existing folder. Keep assets, .proton, GameData/hdd, settings.toml,
textures and cache. The old updater cannot install the new pipeline/integration
files. Run setup again when prompted; the retained ISO is reused.
RecompLauncher users run Easy Setup again after its package update; managed
data remains in RECOMPLAUNCHER_DATA. Standalone and managed saves are separate.
The optional diagnostic checkbox writes a bounded local launch report into
GameData/logs, never uploads it, and resets to off when setup closes.

Move the whole folder to preserve portability. Saves: GameData/hdd.
Settings: GameData/settings.toml. Clean packages contain no original game assets,
saves, personal settings, HD replacements or caches. Each installation creates
its own saves and settings. This candidate has not been published.

