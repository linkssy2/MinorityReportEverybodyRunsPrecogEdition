# Steam Deck / Proton shader installation repair

For Precog Edition **0.1.0**, if installation fails during shader preparation (GitHub issue #1):

1. Close the game and launcher.
2. Download [Precog-Edition-0.1.0-Shader-Compiler-Fix.zip](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases/download/v0.1.0/Precog-Edition-0.1.0-Shader-Compiler-Fix.zip).
3. Extract it into your existing Precog Edition folder, merging its **GameData** folder with yours. Confirm that **GameData/d3dcompiler_47.dll** sits beside **MinorityReport.exe** and **Precog Shader Prep.exe**. Do not put it inside another GameData folder.
4. Run **INSTALL GAME** again, or start the game from your existing Steam shortcut and let shader preparation retry.

The repair supplies Microsoft's Windows SDK redistributable HLSL compiler. It does not replace the game EXE, ISO, saves, settings, or HD pack. Existing valid shader caches remain; installation creates compiler-specific cache entries as needed. No winetricks operation or system DLL replacement is required. The repair also works with the Windows package.

Download the adjacent `.sha256` file to verify the archive. On Linux use `sha256sum -c Precog-Edition-0.1.0-Shader-Compiler-Fix.zip.sha256`. On Windows use `Get-FileHash` with SHA256 and compare the result.

## What was verified

- The reported shader's `1.#INF` token reproduces the exact line-45 parser error under Wine 11. Standard HLSL infinity syntax compiles successfully.
- With the bundled compiler, the **unchanged published 0.1.0 helper** passes all **176 shaders**, a second run uses **176 cache hits**, and the installation receipt passes validation under Wine 11.
- The corrected helper passes the same checks on Windows and Wine 11. Windows corruption, missing-source, cache-repair and failed-install recovery tests pass.
- Shader infinity behavior remains bytecode-identical on Windows for zero and dynamic inputs.

This verifies shader preparation, not Steam Deck gameplay, GPU pipeline creation, audio or controls. Steam Deck hardware confirmation is still needed. The Linux game continues to use Proton; it is not a native Linux executable.

The main source branch includes the fix for future builds. The original 0.1.0 platform/source archives and release tag remain unchanged; apply this repair to the existing 0.1.0 downloads. This repair is a manual add-on, not an in-launcher incremental update.
