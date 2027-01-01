# Precog Edition 0.1.5

Standalone launchers now check both GitHub and GitLab for compatible releases. If one service is unavailable, the other can still offer an update. You confirm downloads. RecompLauncher manages its own updates and launches the game directly after Easy Setup. Both packages use a host-neutral profile.

**Use the full download once to enable fallback.** Earlier launchers may only check one host. On Windows, close the game and launcher, back up your saves and settings, then merge the whole ZIP into the existing folder. Keep your ISO, saves, settings and HD textures. On native Linux, replace the AppImage with the launcher closed. Setup may recompile using your retained ISO. Keep old Proton installations separate.

## Downloads

- **Linux** — Get `Precog-Edition-Linux-x86_64.AppImage`. Use a writable drive with permission to run programs and room for the ISO, compilation and optional textures.
- **Windows** — Extract the Windows-x64 ZIP and open **Precog Edition Launcher.exe → Install Game**. Use your supported original USA Xbox ISO on both platforms.
- **Source** — The source ZIP is for development.
- **Optional HD textures** — [Download the three parts from 0.1.0](https://github.com/linkssy2/MinorityReportEverybodyRunsPrecogEdition/releases/tag/v0.1.0). Keep the parts together. On standalone Linux, select **Options → Install HD Textures** and choose part `.001`. Allow 21 GB free for installation. On Windows, join the parts first.

No disc, personal saves or installed HD pack are included.

## Steam Deck and microSD

1. In Desktop Mode, mount your card. Open the AppImage properties in Dolphin and allow execution. Run the AppImage with Steam compatibility mode off.
2. Select **Install Game → Choose Folder**. Pick a dedicated folder on the card, for example `/run/media/deck/CARD/Precog`. Replace `CARD` with your card's actual mount name. The launcher shows the resulting `GameData` path.
3. Choose **Install Here**, select your Xbox ISO and wait for **Play Game**. The game, ISO copy, saves, shaders and installed textures use that folder. Keep the card mounted when playing.
4. You can add the AppImage to Steam as a non-Steam game. Leave forced Proton compatibility off.

**Already installed on the SSD?** Close the game and launcher and back up your saves. Copy the entire `GameData` folder to the card. The default is `~/.local/share/precog-edition/GameData`. Enable hidden files in Dolphin to see `.local`. Open **Options → Install Location → Choose Folder** and select the copied `GameData`. Check your saves before removing the original. The picker remembers the location and leaves the old files untouched. No symbolic links are needed.

**RecompLauncher** uses its own storage. Choose a library on the card before importing the AppImage, then use Easy Setup and Play. The standalone picker does not redirect a managed installation.

## Updating and compatibility

Install the native Linux build separately from older Proton packages. Keep your old installation and saves until you have verified the new setup. The old updater cannot convert it. Standalone Linux updates use a manual AppImage download. A changed build may need to compile again using the retained ISO.

Linux checks used WSL with software Vulkan. Physical Steam Deck performance, audio, controllers and full campaign coverage remain unverified. New shader combinations may still compile during play.
