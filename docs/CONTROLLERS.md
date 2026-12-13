# PlayStation controller support

The v1.0.9 installer includes the Windows x86 PlayStation input module for RE4 UHD 1.1.0. Choose **Install or repair the patch** to update from v1.0.8 or either v1.0.7 build. All three in-game layouts share the existing PlayStation artwork.

## Connecting a controller

Connect a data cable or pair the controller with Windows first. Start with one input provider. To use the sensor and feedback features, disable Steam Input **for RE4 only** and exit any mapper that hides the physical pad. A virtual Xbox device can conceal the original model and can duplicate input if both paths are visible.

| Controller | Supported input and feedback | Limits |
| --- | --- | --- |
| DualShock 2 | DirectInput buttons and PlayStation legends through recognized adapters | USB adapter required. Its hardware determines axes, buttons and vibration. |
| SIXAXIS and DualShock 3 | HID buttons, sticks, triggers, tilt and player lights. DualShock 3 also supports vibration. | Windows must expose compatible reports. Bluetooth can require a compatible driver and pairing stack. SDL exposes the accelerometer on this path. |
| DualShock 4, revisions 1 and 2, wireless adapter | Motion, touchpad, battery light and vibration | USB, Bluetooth or the official receiver, subject to driver capabilities |
| DualSense and DualSense Edge | Motion, touchpad, battery light, vibration and variable trigger resistance. Edge adds four optional button shortcuts. | USB and Bluetooth use the available HID features. Four-channel actuator audio requires a matching wired Windows endpoint. |

For PS3 see the [SDL driver notes](https://wiki.libsdl.org/SDL3/SDL_HINT_JOYSTICK_HIDAPI_PS3) and [DsHidMini documentation](https://docs.nefarius.at/projects/DsHidMini/). The patch leaves drivers, pairing and the Windows default audio device alone. Enhanced wireless reporting can affect DirectInput until the pad is powered off and back on. See [SDL enhanced reports](https://wiki.libsdl.org/SDL3/SDL_HINT_JOYSTICK_ENHANCED_REPORTS).

## In play

* Hold L2 to blend motion into the right stick. Roll or tilt on PS3, or use the gyro on PS4 and PS5. The accelerometer helps compensate for pad orientation. Release L2 to recenter. Swiping while holding L2 also adjusts the view. Clicking the touchpad sends Back.
* On DualSense, L2 engages light resistance and R2 changes the second stage. Releasing L2 or losing window focus clears resistance. These effects follow controller input across layouts. They are independent of the current in-game item.
* The PS4 and PS5 light is blue by default, amber during charging and red at 15% battery or below. PS3 uses player LEDs.
* The original game sends two motor intensities. On a wired DualSense, the patch matches the HID device and audio endpoint by Windows [container ID](https://learn.microsoft.com/windows-hardware/drivers/install/devpkey-device-containerid). It requires a shared 48 kHz quad float endpoint. It synthesizes two smoothed signals on channels 3 and 4 and sends silence on the front pair. On Bluetooth or without that match, it uses conventional vibration. See [Sony's PC connection notes](https://www.playstation.com/en-us/support/hardware/pair-dualsense-controller-bluetooth/).
* The microphone, controller speaker, headset routing, system buttons and onboard profiles remain under system or firmware control.

## Local settings

Edit the existing `[CONTROLLER]` section of `Bin32/dinput8.ini` and restart RE4. These optional defaults apply when the keys are missing.

```ini
[CONTROLLER]
PlayStationHID=1
PS3SixaxisDriver=0
MotionSensitivity=100
ControllerTouchpad=1
AdaptiveTriggers=1
ControllerLights=1
USBHaptics=1
EdgeRight=0
EdgeLeft=0
EdgeFnRight=0
EdgeFnLeft=0
PromptStyle=auto
PromptStyleXInput0=auto
PromptStyleXInput1=auto
PromptStyleXInput2=auto
PromptStyleXInput3=auto
PlayStationProducts=
OriginalProducts=
PromptTrace=0
```

* Set `PlayStationHID=0` to retain the game's original input path and automatic legends. Set `PS3SixaxisDriver=1` only for Sony's sixaxis.sys driver.
* `MotionSensitivity` ranges from 0 to 200. Zero disables motion and swipe input. Individual switches take 0 or 1.
* The four Edge shortcuts are off by default to preserve onboard mappings. Each accepts a decimal XInput button mask. Use 4096 for Cross, 8192 for Circle, 16384 for Square, 32768 for Triangle, 32 for Back or 16 for Start. Firmware may consume Fn presses before the game sees them.
* The global style accepts `auto`, `original` and `playstation`. In auto mode, use the corresponding per-slot key for an anonymous virtual controller. Windows can reassign slot numbers after reconnection. DirectInput accepts up to 64 comma-separated product pairs per list, such as `PlayStationProducts=0079:0006,0810:0001`. OriginalProducts takes priority. These settings change legends only.
* Set `PromptTrace=1` to write device events and slot changes to `dinput8.ini.prompts.log`. The normal compatibility log records bridge initialization.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Only Xbox symbols appear | Set `PromptStyle=auto` and press a button. If a mapper hides the model, set the matching `PromptStyleXInput0` through `PromptStyleXInput3` value to `playstation`. |
| One press moves two rows | Exit the external mapper or disable Steam Input for RE4. If you prefer your mapper, set `PlayStationHID=0` and keep its input path. |
| Motion never engages | Check `PlayStationHID=1` and `MotionSensitivity=100`, restart RE4 and hold L2. Check that Windows exposes a compatible sensor. |
| DualSense vibrates without USB haptics | Use a data cable and check the four-channel audio endpoint. With tracing enabled, `open-usb-haptics` confirms that the patch opened it. |
| The input module is missing | Close RE4 and run **Verify the game files** in the [current installer](../README.md#install-or-upgrade). Choose **Install or repair the patch** if verification fails. |

For a device report, include the model, connection type, Windows driver, active mapper and relevant lines from `Bin32/dinput8.ini.prompts.log`. Set `PromptTrace=0` and restart the game when finished.

## Routing and validation

Physical XInput slots have priority. The bridge opens recognized PS3, PS4 and PS5 HID gamepads on free slots and skips their duplicate DirectInput products. When [Steam Input](https://partner.steamgames.com/doc/api/ISteamInput#GetControllerForGamepadIndex) reports a PlayStation family, that family stays with Steam. Two identical models with different routing cannot always be disambiguated. Avoid mixing providers for identical pads.

The catalog holds 222 vendor and product ID pairs for automatic legends, including adapters and licensed variants. This count measures identifiers. Physical validation is tracked separately. Some models share an ID. The [0810:0001 Twin USB adapter](https://github.com/nefarius/DsHidMini/blob/master/docs/TWIN_USB_ADAPTER.md) additionally requires both joystick collections. Unknown devices retain their original legends.

See [Build and verify](BUILD.md) for the build procedure and the virtual device tests. The installer includes the SDL 3.4.22 x86 runtime and its license.

To verify the catalog separately, save [controller_list.h](https://raw.githubusercontent.com/libsdl-org/SDL/b08d543fe2fc7995e51dceb481cbc71fc7ad609c/src/joystick/controller_list.h) and [gamecontrollerdb.txt](https://raw.githubusercontent.com/gabomdq/SDL_GameControllerDB/7593c5fe37f730b9a0dba7f60e1cb2d22ee6e4de/gamecontrollerdb.txt) in one directory and run `python tools/controller_ids.py DIRECTORY --check`. The generator retains only numeric product pairs. The game never downloads a controller list.

Virtual tests verify input mapping, simulated sensor data, feedback commands, slot contention, reconnection and waveform bounds. Physical verification must cover USB and Bluetooth separately, with a working Windows driver, an Xbox controller alongside the PlayStation pad, focus changes, menu navigation, sustained gameplay and reconnection. Check the logs for the actual connection mode, sensor availability and audio endpoint selection.
