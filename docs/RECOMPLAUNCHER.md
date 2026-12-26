# RecompLauncher and diagnostics

The Windows ZIP and native Linux AppImage include recomplauncher.json.
Linux uses AppRun with the bundled native toolchain. Managed data is under
RECOMPLAUNCHER_DATA/GameData, including assets/game.iso and hdd. Select
the library location in RecompLauncher. See [Linux setup](../linux/README.md).

## Windows

Easy Setup validates and copies your supported original Xbox ISO into
RECOMPLAUNCHER_DATA/assets, then prepares shaders. No original game files are
included. The managed installation is separate from standalone installations.
Saves are in RECOMPLAUNCHER_DATA/GameData/hdd; settings are in GameData/settings.toml.
The manifest exposes those paths to backup and configuration tools.

After a package update, run Easy Setup again. Existing ISO, saves, settings,
HD textures and caches stay in place. Program files are hash-checked, changed
files are replaced, and unmodified obsolete program files are removed. A failed
preparation leaves Play blocked until setup succeeds. The adapter waits for
the game to exit so the external launcher can perform its save backup.
Standalone update checks are disabled when RECOMPLAUNCHER=1.

Windows launcher Options includes an off-by-default diagnostic checkbox.
It records build hashes and up to one hour of process memory/CPU samples, plus
exit status, in GameData/logs/support-*.txt. Keep the launcher open during capture.
Standalone Linux offers a next-play diagnostic log in GameData/logs/native-diagnostics.log. Review reports before sharing them.

Bundled Python is the same Python 3.12 embedded distribution used by the local
Urban Chaos project, copied byte-for-byte with LICENSE.txt. It runs the managed
adapter without requiring a system Python installation. The standalone Linux AppImage bundles Python and Tk.

Source archives exclude these binaries. Before packaging from source, run
`python tools/stage_launcher_python.py "<extracted runtime>/tools/python"`.
The staging script verifies every file against launcher/python-files.json.

Verification distinguishes adapter/schema/package tests from the external
RecompLauncher UI and actual Linux/Steam Deck gameplay. See the release report
for the completed checks; no unsupported live acceptance is implied.
