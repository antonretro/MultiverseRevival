# Multiverse Revival player guide

**Beta 9 · The Polish Pass** · [Download](https://www.antonretro.com/library/mario-multiverse-revival/) · [Release notes](https://github.com/antonretro/MultiverseRevival/releases/tag/v1.0-beta9)

[Android](#android) · [Install](#install) · [First level](#first-level) · [Themes](#themes) · [Import](#import) · [Multiplayer](#multiplayer) · [Updates and recovery](#updates-and-recovery) · [Testing](#testing)

## Android

**Yes, Revival runs on Android.** [Download the Beta 9 APK](https://github.com/antonretro/MultiverseRevival/releases/download/v1.0-beta9/MultiverseRevival-1.0-Beta9-Android.apk) for phones, tablets and TV boxes with 32-bit or 64-bit ARM processors. The minimum Android version is 5.0. Performance varies by device.

1. Open the downloaded APK. If you already have Revival, back up your work first and choose the update option when available.
2. Launch the game. Use touch on a phone or tablet, or try a controller on your TV.
3. Choose **Get themes** for optional downloads. To play offline, press **Back** and choose a built-in stage under **Levels**.

## Install

Choose one file for your system. You can launch the game and play offline without Discord, a tester account or additional game files.

| System | First launch |
| --- | --- |
| Windows | Extract the ZIP, then open MultiverseRevival.exe. |
| macOS | Unzip and move MultiverseRevival.app to Applications. The universal app targets macOS 11 and later on Intel and Apple silicon. It is not notarized and may be blocked. |
| Linux | Extract the tar.gz, then run MultiverseRevival inside the extracted folder. |
| Android | Open the APK on your phone, tablet or TV box. The file includes 32-bit and 64-bit ARM builds. |
| New 3DS | Extract to the SD card root and open the .3dsx in the Homebrew Launcher. Keep the .pak alongside your installation. |
| Wii U | Extract to the SD card root and launch from the Wii U Menu with Aroma. Keep the data folder. |
| Wii | Extract to the SD card root and start the game from the Homebrew Channel. |

## First level

1. On the welcome screen, choose **Get themes** to browse optional styles or press **Back** to start with Candy Arcade and Stickman.
2. Open **Levels** and choose a built-in stage using an installed style. To try a [community level](https://levels.antonretro.com/), copy its full code and paste it under **Levels → Online**.
3. Review any required styles before agreeing to download them. You can skip optional costumes.

Replay the introduction in **Help → Menu tour**. Prefer text to pictures? **Options → Video → Main menu → List** keeps the same modes and toolbar as Cards.

## Themes

Open the download icon on the main menu. In **Styles**, select a style, review the size and choose **Install**. The first style that needs Mario Core includes it in the download. [Browse the catalog](https://themes.antonretro.com/).

If a personal level uses an unavailable style, the game may suggest a compatible substitute. Save a separate copy and check the result before sharing. A different style can change how the level plays.

## Import

On desktop, drop a level file on the title screen or Levels. Choose play or edit. Drop multiple files to add them to **My Levels**. Keep a backup of the original files. To install an entire online pack, open **Levels → Online → Packs**.

## Multiplayer

**On one device**, choose **Multiplayer → Local play**, pick a level and choose shared co-op or a split-screen race. Select both players’ characters in turn.

**Online rooms are experimental on Windows and Android.** Everyone needs matching versions, levels and packs. Use the same server in **Options → Server**.

1. The host picks **Multiplayer → Host a room**, a level and two to four players including the host.
2. Share the code privately. Guests use **Multiplayer → Join a friend → Enter room code**.
3. Choose a character and select **Ready**. At the end, everyone must agree to a rematch. After a disconnect, start a new room and share the new code.

LAN discovery and spectating are outside Beta 9. [Private room details](https://github.com/antonretro/MultiverseRevival/blob/v1.0-beta9/docs/Friend-play.md#private-co-op-rooms)

## Workshop preview

The desktop build includes experimental tools. On the title screen, press **F6** to open them and **Esc** to leave. Use a copy of a level while experimenting.

| Key | Tool | Try this |
| --- | --- | --- |
| 1 | Worlds | Press E to edit, A to add a node and S to save. |
| 2 | Tracks | Place waypoints with Enter. Save the level in the editor after changing tracks. |
| 3 | Gallery | Tab switches between enemy icons and installed styles. |
| 4 | Characters | Available looks depend on the installed artwork. |
| G | Ghost race | Toggle ghost recording in the Workshop and restart the stage for a full run. |

## Updates and recovery

- **Before updating**, back up your saved levels and custom packs. With update checks enabled, restart online and open the title screen notice.
- **No update notice?** Download the appropriate file from the [release page](https://github.com/antonretro/MultiverseRevival/releases/latest). Compare the file’s SHA-256 with SHA256SUMS.txt from the same release.
- **Game won’t start?** On desktop, extract a fresh copy in a separate folder. Test it with an included style before moving custom files. On Android, install the APK over the current app. Avoid uninstalling or clearing app data while troubleshooting.
- **One level fails?** Try a built-in stage. Note the name of the missing style and whether the problem occurs in a subarea. Keep your original level.
- **Still stuck?** [Report a problem](https://github.com/antonretro/MultiverseRevival/issues/new) with the build, device, steps and what you expected. Omit room codes and personal information.

## Testing

You can play the public release immediately. Testing and feedback are optional.

- **First launch** — Can you reach a level with the included styles while offline?
- **Updating** — Are your saved levels and installed packs still there after the update?
- **Controls** — Can you reach every option with your preferred input device?

If something fails, [search existing reports](https://github.com/antonretro/MultiverseRevival/issues) or share a short description of what happened. A useful report can be as simple as “Beta 9 on Android 13, touch controls. I opened Levels, tapped my saved stage and the game returned to the title screen.” Screenshots are optional.

Inspired by the organization of the [original SFMB wiki](https://neoarc.github.io/wiki/sfmb_betatest/). These instructions apply to Revival.
