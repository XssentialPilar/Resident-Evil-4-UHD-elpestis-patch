# Resident Evil 4 UHD — Elpestis Patch

*Spes in Peste* · A community patch by Diego Porro for **Resident Evil 4 (2005)**, Steam UHD edition.

[**Download v1.0.6 for Windows**](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.6/Elpestis-Patch-v1.0.6-Windows.exe) · [Release notes](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/tag/v1.0.6) · [SHA-256](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.6/SHA256SUMS.txt) · [Build from source](docs/BUILD.md)

![Leon on the village trail with the HUD at the lower right on a 16:10 display](docs/media/forest.jpg)

Elpestis adjusts the camera and HUD to your display, models how sound travels through the environment, and adds settings to the game's own **Options** menu. Version 1.0.6 addresses slow motion during rapid frame-rate changes, stalled animation blends, and freezes when returning from menus.

## Install or upgrade

1. Close the game and run [Elpestis-Patch-v1.0.6-Windows.exe](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.6/Elpestis-Patch-v1.0.6-Windows.exe).
2. Choose your language and select the Steam folder containing `BIO4`. To find it, open **Steam → Library → Resident Evil 4 (2005) → Manage → Browse local files**.
3. Choose **Install or repair the patch**. You can install over an earlier version.
4. Start the game from Steam and open **Options**.

**Compatibility.** Use the 2014 Steam port, app ID `254700`. Setup replaces `Bin32/bio4.exe` and `Bin32/dinput8.dll`. Other mods that replace either file need a compatible build. Setup preserves saves, game data, and `dinput8.ini`.

## In the game

| Area | What changes |
| --- | --- |
| Display | Camera, HUD, prompts, and in-engine scenes adapt to the aspect ratio. Choose full screen, borderless, or windowed mode and set VSync. |
| Timing | Gameplay tracks variable frame times. Door events use the game's original timing, and input repeat stays independent of simulation recovery. |
| Spatial audio | Walls attenuate voices. Openings affect how outdoor sound reaches the listener. Reflections vary with the surrounding space. |
| Sound | Adjust master, music, effects, and cutscene levels or switch on Dynamic Volume for an automatic mix. |
| Controls | Set controller sensitivity, toggle sprint, enable reload without aiming, and flip inventory items with the keyboard. |
| Languages | Choose from eight in-game languages and control subtitles separately. |
| Extras | Adjust image processing, water, item previews, startup, controller behavior, and two optional sound effects. |

| Interaction prompt at a typewriter | Exterior opening in a village house |
| :---: | :---: |
| [![Leon at a typewriter with the Spanish save prompt](docs/media/typewriter.jpg)](docs/media/typewriter.jpg) | [![Leon inside a house facing an open window](docs/media/window.jpg)](docs/media/window.jpg) |

*In-game screenshots captured during development at 1920 × 1200. Select either image to view it at full size.*

## How sound travels through an opening

[![A villager calls to Leon inside a house. The dashed red line meets the wall, while the green path reaches Leon through an open window.](docs/media/spatial-audio.jpg)](docs/media/spatial-audio.jpg)

*Illustration of the spatial audio model. The red cross marks an obstructed line of sight. A muffled voice can still carry through the wall.*

The patch checks both segments of the green path against the game's collision geometry. It samples the opening at three heights to estimate its clear area. A narrower gap, a longer route, or a sharper bend can make the voice quieter.

As Leon moves, outdoor ambience shifts toward the opening while a diffuse background remains audible. Nearby surfaces and the size of the enclosed space shape the reflections and how quickly they fade.

[Explore the settings and audio model](docs/FEATURES.md) · [See the frame-time results](docs/FEATURES.md#frame-time-results)

## Verify or remove

Run the installer again with the game closed.

- **Verify the game files** checks the executable and companion DLL.
- **Install or repair the patch** replaces missing, altered, or outdated patch files.
- **Remove the patch and restore the previous files** restores the state recorded at first installation. Keep `Bin32/.elpestis` intact for recovery. Setup can reconstruct the stock executable for recognized older installations without a restore point.

The offline installer targets Windows 7 and later and supports [12 languages](docs/FEATURES.md#languages). Steam and the game have separate system requirements.

[Source and test guide](docs/BUILD.md) · [Third-party notices](NOTICE.md) · [Report an issue](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/issues)
