# Resident Evil 4 UHD — Elpestis Patch

*Spes in Peste* · A community patch by Diego Porro for **Resident Evil 4 (2005)**, Steam UHD edition.

[**Download v1.0.9 for Windows**](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.9/Elpestis-Patch-v1.0.9-Windows.exe) · [Release notes](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/tag/v1.0.9) · [SHA-256](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.9/SHA256SUMS.txt) · [Build from source](docs/BUILD.md)

**Elpestis automatically adapts the camera and interface to any aspect ratio the game can render.** It preserves the original 16:9 view without cropping, stretching, or squashing the image. The patch reads the active resolution and adjusts the layout for you, so there's no aspect ratio preset to select or HUD scale to configure.

![Leon facing two crows on the village trail, with the HUD at the lower right in Elpestis Patch v1.0.6](docs/media/village-trail.png)

*The village trail at 1920 × 1200 (16:10). The camera shows more above and below the original frame while Leon's health meter stays round and anchored to the lower-right corner.*

Elpestis also adjusts gameplay timing when frame rates fluctuate, models sound passing through openings and adds settings to the game's own **Options** menu.

**New in v1.0.9** — The Controls diagram follows the last active gamepad across all three layouts. Options and Brightness switch their button hints as you change input devices. This update also fixes a menu audio crash during language changes and adds diagnostics for early graphics failures.

To update from v1.0.8 or either v1.0.7 build, close RE4 and choose **Install or repair the patch**. Your settings are preserved.

## Install or upgrade

1. Close the game and run [Elpestis-Patch-v1.0.9-Windows.exe](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.9/Elpestis-Patch-v1.0.9-Windows.exe).
2. Choose your language and select the Steam folder containing `BIO4`. To find it, open **Steam → Library → Resident Evil 4 (2005) → Manage → Browse local files**.
3. Choose **Install or repair the patch**. You can install over an earlier version.
4. Start the game from Steam and open **Options**.

**Compatibility.** Use the 2014 Steam port, app ID `254700`. Setup replaces `Bin32/bio4.exe` and `Bin32/dinput8.dll`. It also installs `Bin32/Elpestis-SDL3.dll` and its license. Other mods replacing these files need a compatible build. Setup preserves saves, game data, and `dinput8.ini`.

## PlayStation controllers

Connect your controller to Windows, then press a button in RE4. The game switches to PS4-style symbols in gameplay, illustrated tutorials and all three controller layouts. **Options → Controls** updates the controller name and help text in the selected language. Xbox input restores the Xbox 360 labels. Keyboard and mouse input restores the appropriate key prompts.

| Controller | What to expect |
| --- | --- |
| DualShock 2 | Recognized USB adapters select PlayStation symbols. The adapter determines which controls reach Windows. |
| SIXAXIS and DualShock 3 | Tilt controls and player lights with a compatible Windows driver. DualShock 3 also supports vibration. |
| DualShock 4 | Gyro, touchpad, vibration and battery light over USB, Bluetooth or the official receiver. |
| DualSense and DualSense Edge | Gyro, touchpad, battery light and adaptive triggers. A compatible USB audio endpoint enables synthesized haptics. Bluetooth uses conventional vibration. Edge shortcuts are optional. |

Hold **L2** to use motion input and release it to recenter. If the symbols change but motion or feedback is missing, check whether Steam Input or a mapper is handling the pad. [Connection and settings guide](docs/CONTROLLERS.md) · [Button artwork and layouts](docs/PLAYSTATION.md)

Input tests cover six virtual profiles. The final build still needs in-game testing across physical controllers, USB and Bluetooth. See the [prompt guide](docs/PLAYSTATION.md) if a mapper hides the controller model.

## How the picture fits your monitor

For automatic desktop resolution, open **Options → Video Settings → Display Mode** and choose **Borderless**. The game fills the active monitor at its current desktop resolution. In **Full Screen** or **Windowed** mode, you can choose a resolution yourself. Whenever the game applies a new resolution, Elpestis recalculates the camera and interface from the actual width and height.

| Screen shape | What you see during gameplay |
| --- | --- |
| 16:9, such as 1920 × 1080 | The original camera framing and interface proportions. |
| Taller than 16:9, including 16:10, 4:3, and 5:4 | The full horizontal view, with more of the scene visible above and below. |
| Wider than 16:9, including ultrawide and 32:9 | The full vertical view, with more of the scene visible to the left and right. |

- **HUD and prompts.** Health and ammunition stay together in the lower-right corner. Interaction buttons and their labels stay aligned near the bottom of the screen.
- **Menus and inventory.** Text, icons, and menu artwork keep their proportions. The pointer and clickable areas follow the same layout. Where a menu background needs extra space, the patch extends its edges.
- **Cutscenes.** Elpestis adjusts the camera and removes fixed black bars in real-time cutscenes. Prerendered videos retain their recorded framing and may still show bars.
- **Refresh rate.** Full-screen mode selection prioritizes the requested resolution, then the supported refresh rate closest to the desktop setting. You can switch **VSync** on or off directly below **Display Mode**.

The [display tests](tests/aspect.cpp) cover ten distinct resolutions, including 5120 × 1440, portrait 720 × 1280, and a custom 1173 × 851 window.

## Gameplay and settings

| Area | What changes |
| --- | --- |
| Timing | Gameplay follows elapsed time as frame rates fluctuate. Door transitions retain their original timing. Pauses and inventory changes clear pending time so gameplay resumes without a catch-up burst. |
| Spatial audio | Walls attenuate voices. Openings affect how outdoor sound reaches the listener. Reflections vary with the surrounding space. |
| Sound | Adjust master, music, effects, and cutscene levels. **Dynamic Volume** hides the four manual controls, keeps your saved levels, and gently lowers music and effects during dialogue. |
| Controls | Set controller aiming sensitivity from 50% to 400%, toggle sprint, enable reload without aiming, and flip inventory items with the keyboard. |
| Languages | Switch between eight in-game languages during the same session and control subtitles separately. Both preferences are saved in `Bin32/dinput8.ini`. |
| Extras | Adjust sharpness, orange tint, film grain, water, and pickup transparency. Skip startup logos, shorten the exit fade, remove the extra stick dead zone, restore the GameCube knife sound, or quiet Ashley's armor. |

| Interaction prompt at a typewriter | Exterior opening in a village house |
| :---: | :---: |
| [![Leon at a typewriter with the Spanish save prompt](docs/media/typewriter.jpg)](docs/media/typewriter.jpg) | [![Leon inside a house facing an open window](docs/media/window.jpg)](docs/media/window.jpg) |

*In-game screenshots captured during development at 1920 × 1200. Select either image to view it at full size.*

## How sound travels through an opening

A wall can muffle a voice while an open window lets it reach Leon more clearly. The patch checks the path from the speaker to the opening and from there to Leon against the game's collision geometry. It samples the opening at three heights to estimate its clear area. A narrower gap, a longer route, or a sharper bend can make the voice quieter.

As Leon moves, outdoor ambience shifts toward the opening while a diffuse background remains audible. Nearby surfaces and the size of the enclosed space shape the reflections and how quickly they fade.

[Explore the settings and audio model](docs/FEATURES.md) · [See the frame-time results](docs/FEATURES.md#frame-time-results)

## Verify or remove

Run the installer again with the game closed.

- **Verify the game files** checks the executable, both DLLs and the SDL license.
- **Install or repair the patch** replaces missing, altered, or outdated patch files.
- **Remove the patch and restore the previous files** restores the state recorded at first installation. Keep `Bin32/.elpestis` intact for recovery. Setup can reconstruct the stock executable for recognized older installations without a restore point.

The offline installer targets Windows 7 and later and supports [12 languages](docs/FEATURES.md#languages). Steam and the game have separate system requirements.

[Exact installer source](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/tree/v1.0.9) · [Source and test guide](docs/BUILD.md) · [Third-party notices](NOTICE.md) · [Report an issue](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/issues)
