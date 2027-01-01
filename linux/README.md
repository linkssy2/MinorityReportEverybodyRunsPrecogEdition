# Precog Edition on Linux

This experimental x86-64 build runs the game with SDL3 and Vulkan. It imports the supported USA Xbox ISO and compiles the game locally. The AppImage contains the host runtime, recompiler and build inputs. Keep the generated executable and game data private.

## First install

Use an x86-64 Linux desktop with working Vulkan drivers. On Steam Deck, start in Desktop Mode. Leave compatibility mode off. The AppImage includes Python, Clang, LLD, headers and link libraries. Allow room for a copy of your ISO and temporary compilation files. Setup verifies the disc, compiles the game and prepares Vulkan shaders on your GPU before marking the installation ready.

**RecompLauncher** — Import the local AppImage, select your Xbox ISO in setup and wait for compilation and Vulkan preparation to finish. Use **Play** in RecompLauncher to start the native game directly. The managed installation keeps its own saves and settings.

**Standalone** — Make the AppImage executable and open it. Choose **Install Game**, pick your Xbox ISO and wait for **Play Game**. Open **Options** to install HD textures or enable diagnostics for the next play session. **Check for Updates** can open the latest native release on GitHub or GitLab for a manual download. Close the launcher before replacing the AppImage and keep your GameData folder. Linux does not apply Windows update patches.

For command-line setup, run these commands from the download directory.

```sh
chmod +x Precog-Edition-Linux-x86_64.AppImage
./Precog-Edition-Linux-x86_64.AppImage prepare "/path/to/your game.iso"
./Precog-Edition-Linux-x86_64.AppImage play
```

Running the AppImage without arguments opens the Precog Edition launcher. If FUSE is unavailable, use `--appimage-extract` once and run `./squashfs-root/AppRun` with the same arguments.

Standalone data lives under `$XDG_DATA_HOME/precog-edition/GameData`, normally `~/.local/share/precog-edition/GameData`. RecompLauncher uses `$RECOMPLAUNCHER_DATA/GameData`. Keep the ISO in `assets/game.iso`. A changed kit triggers a local rebuild on next play. Back up `hdd` before testing. Legacy Proton installs stay separate. Never overwrite an existing save tree with a test folder.

## Steam Deck and microSD

1. In Desktop Mode, mount your card. Open the AppImage properties in Dolphin and allow execution. Run the AppImage with Steam compatibility mode off.
2. Select **Install Game → Choose Folder**. Pick a dedicated folder on the card, for example `/run/media/deck/CARD/Precog`. Replace `CARD` with your card's actual mount name. The launcher shows the resulting `GameData` path.
3. Choose **Install Here**, select your Xbox ISO and wait for **Play Game**. The game, ISO copy, saves, shaders and installed textures use that folder. Keep the card mounted when playing.
4. You can add the AppImage to Steam as a non-Steam game. Leave forced Proton compatibility off.

**Already installed on the SSD?** Close the game and launcher and back up your saves. Copy the entire `GameData` folder to the card. The default is `~/.local/share/precog-edition/GameData`. Enable hidden files in Dolphin to see `.local`. Open **Options → Install Location → Choose Folder** and select the copied `GameData`. Check your saves before removing the original. The picker remembers the location and leaves the old files untouched. No symbolic links are needed.

**RecompLauncher** uses its own storage. Choose a library on the card before importing the AppImage, then use Easy Setup and Play. The standalone picker does not redirect a managed installation.


Existing linked folders are also supported. Mount the card before launching.

## Optional HD textures

Keep the three original HD ZIP parts together with their original names. Close the game and allow 21 GB free. The following command verifies the joined archive against the published SHA-256 and installs it into the standalone game folder. You can also supply the joined ZIP. The installer leaves an existing replacement folder untouched.

```sh
./Precog-Edition-Linux-x86_64.AppImage install-hd "/path/to/Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.001"
```

For RecompLauncher, open its game data folder and extract the [verified ZIP](../docs/HD-DOWNLOAD.md) there. Check that you have `GameData/textures/replacement/precog-hd/manifest.json`. Launch the game, go to **Graphics → Quality**, enable **HD Texture Pack** and **HD Menus**, then **Save Settings**. **Ambient Occlusion** uses AMD FidelityFX CACAO and works independently. In shoulder camera mode, use **Lock on / release** to highlight an enemy.

## Current limits

Setup covers captured shaders and draw pipelines plus the Vulkan effects. Other levels, driver changes and different graphics settings can require more compilation. Cache reuse depends on your Vulkan driver. Restart after changing MSAA. Stereo is the only audio mode. Physical Steam Deck, Flatpak, real controllers, audible output and full campaign play still need testing. The previous Proton package and its updater cannot convert an installed copy in place.

## Maintainer build

The packaging environment uses Ubuntu 22.04 with Python 3.10, Clang and LLD 14, GCC 12 development files, glslangValidator and spirv-val. Keep the private native shader capture set in `$BUILD/native-shaders` with the matching `draw-states.bin` and `vs_*.hlsl` and `ps_*.hlsl` files. The captured states refer to native Vulkan module hashes. Recapture after shader generator or pipeline layout changes.

Use a private development tree prepared with the original title inputs and generated headers. Use a fresh Ninja directory. DEPS contains the sdl3-src and tomlplusplus-src trees. EXTRA contains imgui 1.91.9b, stb, glslang, the AppImage type 2 runtime-x86_64 and appimage-license.txt. For the standalone launcher, install python3-tk, libtk8.6, libtcl8.6, tk8.6-blt2.5 and libxss1 on the build machine or unpack their Ubuntu packages into `$BUILD/tk-runtime`. The package step also requires GNU binutils, mksquashfs and a native xbe_recomp compatible with the project SDK.

```sh
cmake -S linux -B "$BUILD" -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DDEPS="$DEPS" -DEXTRA="$EXTRA"
ninja -C "$BUILD" MinorityReport
python3 linux/package.py "$BUILD" "$EXTRA" "$XBE_RECOMP" out/native-linux
```

Use the project default DEPS path for packaging. The CMake executable embeds private title data. Never distribute it. Only the AppImage is a distribution candidate. Extract the image into a fresh folder and run `python3 linux/test_native.py /path/to/squashfs-root /path/to/recomplauncher.schema.json` with jsonschema installed. Check a clean ISO install and a relaunch before recording the SHA-256 sidecar used by the release packager.

The Vulkan runtime derives from the [digitalpigskin XboxXBERecomp fork](https://github.com/digitalpigskin/XboxXBERecomp). See [upstream notes](vendor/UPSTREAM.md), [license](vendor/LICENSE) and [third-party notices](vendor/THIRD_PARTY.txt).
