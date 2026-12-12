# Elpestis Patch v1.0.7

**PlayStation input and automatic prompts for Resident Evil 4 UHD** · Steam edition (2014), app ID 254700

## Install or upgrade

If you installed the first v1.0.7 build, download the updated installer and run it again. Both builds have the same version number. The updated download is **6,636,325 bytes**.

1. Close the game and run [Elpestis-Patch-v1.0.7-Windows.exe](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.7/Elpestis-Patch-v1.0.7-Windows.exe).
2. Choose your language and select the Steam game folder containing `BIO4`.
3. Choose **Install or repair the patch**. Existing installations can update directly.
4. Launch the game from Steam. Use a supported controller to switch the prompts.

The offline installer includes all the required controller artwork and supports 12 languages. Setup targets Windows 7 and later. The game and Steam have their own system requirements. Setup replaces `Bin32/bio4.exe` and `Bin32/dinput8.dll`. It also installs `Elpestis-SDL3.dll` and its license in `Bin32`. Check compatibility with other mods that use those files. Saves, settings and the original game data folder stay in place.

## What's new

- Recognized PlayStation input selects PS4-style symbols for gameplay, menus, inventory, map, rankings and illustrated tutorials. All three control layouts have matching diagrams.
- **Options → Controls** updates the controller name and help text in all eight game languages. Xbox input restores the game's original Xbox 360 text. Keyboard and mouse input restores the appropriate key legends.
- The companion prepares the alternate textures as resources load. Switching devices requires no menu restart or polling delay.
- Setup recognizes v1.0.6 and the earlier v1.0.7 installer during upgrades, including installations missing their previous restore point. Run setup again to verify, repair or remove the patch.

## Controller compatibility

The updated installer adds PlayStation HID support, including motion input, touchpad controls, vibration and DualSense trigger resistance on compatible devices. USB actuator audio requires a matching four-channel Windows endpoint. DirectInput checks the active product ID. XInput uses the active slot reported by Steam Input. A virtual Xbox device can hide the connected PlayStation model. In that case, set `PromptStyle=playstation` under `[CONTROLLER]` in `Bin32/dinput8.ini` and restart the game. This forces PlayStation artwork for all gamepads. Use `auto` to restore automatic selection.

The automated tests covered 220 original Direct3D 9 textures and 40,000 simulated PlayStation-to-Xbox changes. Six controller profiles passed virtual input tests. Physical USB and Bluetooth behavior and end-to-end latency remain unverified.

## Verification

Installation, verification and removal passed in all 12 installer languages. Upgrades from v1.0.6 and the first v1.0.7 build passed with and without a restore point. A clean rebuild produced the same installer checksum.

## Installer SHA-256

```text
ff05b05e2abbf9ef62ac45906d720f1fa52778e28e284359d974a1e3ddbd5bb2  Elpestis-Patch-v1.0.7-Windows.exe
```

[Controller guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/main/docs/CONTROLLERS.md) · [Settings](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/main/docs/FEATURES.md) · [Build and tests](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/main/docs/BUILD.md) · [Changes since v1.0.6](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/compare/v1.0.6...773afcdfb4d50a9fdb2b6e82c6ea72bfa94e12c8)

[Source for this installer](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/tree/773afcdfb4d50a9fdb2b6e82c6ea72bfa94e12c8). The v1.0.7 tag retains the first build.
