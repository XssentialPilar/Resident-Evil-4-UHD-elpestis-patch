# Resident Evil 4 UHD — Elpestis Patch

*Spes in Peste*

Elpestis Patch is a community patch by Diego Porro for the 2014 Steam edition of Resident Evil 4. It improves display handling, frame pacing, spatial audio, and the game's built-in settings.

**[Download Elpestis Patch for Windows](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/latest)**

The current release is [v1.0.3](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/tag/v1.0.3). Its release page provides the installer and SHA-256 checksum. This repository contains the engine patch, companion DLL, menu translations, installer sources, and build tools.

## Install

1. Close Resident Evil 4.
2. Run the Elpestis Patch Windows installer and choose your language.
3. Confirm the Steam game folder and choose **Install or repair the patch**. If the folder was not detected, open **Steam → Library → Resident Evil 4 (2005) → Manage → Browse local files** and select the folder that opens.
4. When setup finishes, launch the game normally from Steam.

The installer works offline and targets Windows 7 and later. Steam and the game have separate operating-system and runtime requirements. The installer supports English, Spanish, French, German, Italian, Brazilian Portuguese, Japanese, Korean, Simplified Chinese, Traditional Chinese, Russian, and Polish.

## What's included

- **Display and timing.** Adaptive camera and interface framing, adjusted in-engine cutscenes, high-refresh frame pacing, and native fullscreen, borderless, windowed, and VSync settings. Room transitions temporarily use the game's native timing to prevent entry scenes from stalling at high frame rates.
- **Spatial sound.** Geometry-based wall occlusion and paths through openings for voices and environmental audio, plus reflections that change between interiors and outdoor areas.
- **Sound menu.** Master, music, effects, and cutscene volume. Dynamic Volume adjusts the balance in real time and transitions smoothly as dialogue and action change.
- **Languages menu.** Open **Options → Languages** to select English, German, French, Spanish, Italian, Japanese, Traditional Chinese, or Simplified Chinese. Confirm to apply the language during the current session. A change made from the main menu reloads the title screen within the same game process. The separate **Subtitles** switch applies to scenes with native captions. Both preferences are saved in `Bin32/dinput8.ini`.
- **Controls and Extras.** Controller aim sensitivity, press-to-sprint, reload without aiming, keyboard item flipping, selected visual tweaks, the GameCube knife sound, and an option to quiet Ashley's armor.

## Verify, repair, or remove

Run the same installer again. **Verify the game files** reports whether the original game or a complete patch installation is present. **Install or repair the patch** writes the release's patched `Bin32/bio4.exe` and `Bin32/dinput8.dll`, whether the destination files are absent, already patched, or supplied by another mod. It can create `Bin32` if that folder is missing.

Setup saves displaced files under `Bin32/.elpestis/backups`. **Remove the patch and restore the previous files** restores the state recorded when setup first took over those files. On an older, already patched installation with no restore point, setup can reconstruct the stock executable. Saves, game data, and `dinput8.ini` stay in place.

## Compatibility

- Supported Steam app ID `254700`. Select the game folder containing `BIO4`. See [supported build and checksums](docs/BUILD.md#supported-build).
- Setup replaces `bio4.exe` and `dinput8.dll`. A mod relying on different versions of either file needs a compatible build to run alongside Elpestis Patch.
- Prerendered video retains its framing. The acoustic model samples the game's collision geometry, so its results depend on the collision data for the area and any moving objects.

See [release notes](RELEASE.md), [build and test instructions](docs/BUILD.md), and [third-party notices](NOTICE.md).
