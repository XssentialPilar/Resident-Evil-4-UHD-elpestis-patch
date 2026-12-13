# Elpestis Patch v1.0.9 · Player guide

[Installation and recovery](../README.md#install-or-upgrade) · [Controller setup](CONTROLLERS.md) · [Frame-time results](#frame-time-results) · [Build and tests](BUILD.md)

## Display

Open **Options → Video Settings**. Choose **Full Screen**, **Borderless**, or **Windowed** under **Display Mode**. The next row controls **VSync**. The refresh-rate list follows the selected display.

The patch adjusts the camera, interface placement, prompts, and in-engine cutscenes to the display aspect ratio. Prerendered video retains its original framing. The automated suite covers landscape, ultrawide, and portrait resolutions, including 1920 × 1200 and 5120 × 1440.

## Sound

Open **Options → Sound**. Turn **Dynamic Volume** off to reveal **Master Volume**, **Music**, **Sound Effects**, and **Cutscenes**. Turning it on hides those controls and keeps your saved values as the starting mix.

During dialogue, the automatic mix lowers music and effects gradually. Sustained action also reduces the master level slightly. The mix eases back toward its previous levels when the scene quiets down. If a channel is silent, check its manual level first.

### Spatial audio

When a wall interrupts the direct path between a voice and the listener, the patch looks for routes through nearby openings. It estimates the opening's height and samples the clear width at three heights. The route length and available opening affect the result.

For environmental sound, the apparent size of nearby openings changes with distance and angle. A diffuse background remains audible as the directional component fades. The engine smooths brief gaps in geometry measurements and adjusts reflections to the surrounding space. It relies on collision geometry, so a visible opening and its acoustic boundary can differ.

## Controls

The game selects PlayStation symbols for supported Sony pads and returns to its original icons on Xbox input. The Controls menu updates the controller name and its description in the selected language. Moving the mouse changes the input legends while preserving the last controller name. [See device detection, layout coverage and troubleshooting](PLAYSTATION.md).

| Option | Behavior |
| --- | --- |
| Controller Sensitivity | Adjust aiming sensitivity from 50% to 400%. The baseline is 100%. |
| Toggle Sprint | Press the run button once to start running and again to stop. |
| Reload Without Aiming | Use the reload key or the button assigned by your controller layout. |
| Flip Items With Keyboard | While moving an inventory item, use **Insert / Page Up** or **Home / End**. |

### Motion and feedback

The **Controller Sensitivity** slider adjusts aiming in RE4. To adjust motion separately, edit `MotionSensitivity` under `[CONTROLLER]` in `Bin32/dinput8.ini` and restart the game. The default is 100. Set it to 0 to disable motion and touch swipes while retaining stick input.

Hold **L2** for tilt or gyro control on supported devices. With a touchpad, swipe while holding L2 to adjust the view or click the pad to send Back. DualSense users can turn off trigger resistance with `AdaptiveTriggers=0` and choose conventional vibration with `USBHaptics=0`. See [all controller settings](CONTROLLERS.md#local-settings).

## Extras

| Group | Options |
| --- | --- |
| Image | Item Pickup Transparency, Remove Orange Tint, Sharper Image, Remove Film Grain, Improve Water |
| Startup and exit | Skip Startup Logos, Quick Exit |
| Controller | Remove Extra Stick Dead Zone |
| Sound effects | GameCube Knife Sound, Quiet Ashley Armor |

**Skip Startup Logos** takes effect the next time the game starts. **Remove Extra Stick Dead Zone** affects the additional right-stick dead zone on XInput controllers.

## Languages

In **Options → Languages**, choose English, German, French, Spanish, Italian, Japanese, Traditional Chinese, or Simplified Chinese. Confirm the selection to apply it in the current session. Changing languages from the main menu reloads the title screen in the same game process.

**Subtitles** applies to scenes with native captions. The game saves both preferences in `Bin32/dinput8.ini`.

The installer has its own language selector. It supports English, Spanish, French, German, Italian, Brazilian Portuguese, Japanese, Korean, Simplified Chinese, Traditional Chinese, Russian, and Polish.

## Menu stability and startup diagnostics

Changing languages at the title screen now skips the confirmation sound while the game reloads its resources. The audio mixer also stops querying a menu sound once the engine starts releasing it. These changes address a crash during language switching.

During startup, the patch retries a failed texture load, shader compilation or vertex shader creation once. If a retry occurs, check `Bin32/elpestis-startup.log` for the affected stage and both result codes. A second failure returns control to the game's normal error handler. If the game closes before reaching the title screen, include the relevant lines with your issue report when available.

## Frame-time results

The [frame test](../tests/frame-pacing.cpp) runs the clock routines from the patched executable with controlled frame durations. Each row ends after 200 repetitions, without a steady interval at the end to let the simulation catch up.

| Frame sequence in milliseconds | Elapsed time | Simulated in v1.0.5 | Simulated in v1.0.9 | Peak lag in v1.0.9 |
| --- | ---: | ---: | ---: | ---: |
| 85, 5, 5, 5 | 20.000 s | 12.182 s | 20.000 s | 0.00 ms |
| 120, 4, 4, 4 | 26.400 s | 12.311 s | 26.400 s | 20.00 ms |
| 150, 5 | 31.000 s | 20.626 s | 31.000 s | 94.18 ms |

These results measure simulation progress. A frame can still stutter while the clock recovers. Each simulation step is limited to 100 ms, so prolonged drops below 10 FPS can leave the game behind real time. Room entries use separate timing to keep scripted events moving. Pauses, inventory changes, and room changes clear pending recovery.

When reporting a timing issue, include the room, display mode, refresh rate, VSync setting, and whether the slowdown followed a menu or a door transition.
