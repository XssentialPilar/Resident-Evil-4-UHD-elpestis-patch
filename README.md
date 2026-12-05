# Resident Evil 4 UHD — Elpestis Patch

*Spes in Peste*

Elpestis Patch is a community patch by Diego Porro for the 2014 Steam edition of Resident Evil 4. It improves display handling, frame pacing, spatial audio, and the game's built-in settings.

**[Download Elpestis Patch for Windows](https://github.com/XssentialPilar/elpestis-patch/releases/latest)**

## Install

1. Close Resident Evil 4. Start with an unmodified copy of the 2014 Steam edition.
2. Run `Elpestis-Patch-v1.0.0-Windows.exe` and choose your language.
3. Confirm the Steam game folder and choose **Install or repair the patch**. If the folder was not detected, open **Steam → Library → Resident Evil 4 (2005) → Manage → Browse local files** and select the folder that opens.
4. When setup finishes, launch the game normally from Steam.

The installer works offline and targets Windows 7 and later. Steam and the game have separate operating-system and runtime requirements. The installer supports English, Spanish, French, German, Italian, Brazilian Portuguese, Japanese, Korean, Simplified Chinese, Traditional Chinese, Russian, and Polish. The game menus follow the game's own language setting.

## What's included

- **Display and timing.** Adaptive camera and interface framing, adjusted in-engine cutscenes, high-refresh frame pacing, and native fullscreen, borderless, windowed, and VSync settings.
- **Spatial sound.** Geometry-based wall occlusion and paths through openings for voices and environmental audio, plus reflections that change between interiors and outdoor areas.
- **Sound menu.** Master, music, effects, and cutscene volume. Dynamic Volume adjusts the balance in real time and transitions smoothly as dialogue and action change.
- **Controls and Extras.** Controller aim sensitivity, press-to-sprint, reload without aiming, keyboard item flipping, selected visual tweaks, the GameCube knife sound, and an option to quiet Ashley's armor.

## Verify, repair, or remove

Run the same installer again. **Verify the game files** reports whether the original game or a complete patch installation is present. **Install or repair the patch** can restore the patch after Steam replaces the executable or if the patch DLL is missing. **Remove the patch and restore the original game** restores `Bin32/bio4.exe` from the verified backup and removes the patch's `dinput8.dll`.

Setup saves the original executable in `Bin32/.elpestis/bio4.original`. It leaves saves, game data, and existing settings in place. An unrecognized `bio4.exe` or a different `dinput8.dll` stops setup before it makes changes. If setup detects a different loader, follow that mod's removal instructions before installing Elpestis Patch.

## Compatibility

- Supported Steam app ID: `254700`. Setup checks the executable's SHA-256 fingerprint. See [supported build and checksums](docs/BUILD.md#supported-build).
- A mod that replaces `bio4.exe` or supplies its own `dinput8.dll` needs a separate compatible build.
- Prerendered video retains its framing. The acoustic model samples the game's collision geometry, so its results depend on the collision data for the area and any moving objects.

See [release notes](RELEASE.md), [build and test instructions](docs/BUILD.md), and [third-party notices](NOTICE.md).
