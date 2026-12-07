Minority Report Everybody Runs: Precog Edition — maintained source snapshot

Includes project C++ hooks/runtime integration, local Xbox-XBERecomp SDK, tests,
build/preparation scripts, launcher C#/XAML, Linux wrapper and launcher artwork.
No original ISO/XBE/disc files, saves, installed texture pack, generated game C++,
derived private headers, build binaries, caches, logs or credentials are included.

This source snapshot is not a standalone playable package. Use the Windows or
experimental Linux-Proton tar.gz to play.

For development, supply your supported original assets locally in assets/ and
retain your separately owned restoration artwork/catalog under art/hd-restoration.
Some tests also require local analysis fixtures; these private evidence files are
not part of the source ZIP. See project instructions and scripts/build.ps1.
Generated headers/code are rebuilt from the local game. Launcher-only build uses
scripts/build.ps1 -LauncherOnly and the included icon/cover assets.
Requires the existing Windows Visual Studio C++/LLVM toolchain, CMake/Ninja,
Python preparation dependencies and .NET Framework tools used by this project.
Dependencies may need network access on a clean build machine. This source ZIP
has been inventoried and checksum-verified, not rebuilt on a clean machine.

Windows startup was verified after moving the complete playable folder.
Linux uses the Windows game through Proton and remains untested on Linux.
