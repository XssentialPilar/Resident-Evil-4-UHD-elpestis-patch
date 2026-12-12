# Elpestis Patch v1.0.7

**Automatic PlayStation prompts for Resident Evil 4 UHD** · Steam edition (2014), app ID 254700

## Install or upgrade

1. Close the game and run **Elpestis-Patch-v1.0.7-Windows.exe**.
2. Choose your language and select the Steam game folder containing `BIO4`.
3. Choose **Install or repair the patch**. Existing installations can update directly.
4. Launch the game from Steam. Use a supported controller to switch the prompts.

The offline installer includes all the required controller artwork and supports 12 languages. Setup targets Windows 7 and later. The game and Steam have their own system requirements. Setup replaces `Bin32/bio4.exe` and `Bin32/dinput8.dll`. Check compatibility with other mods that use those files. Saves, settings and the original game data folder stay in place.

## What's new

- Recognized PlayStation input selects PS4-style symbols for gameplay, menus, inventory, map, rankings and illustrated tutorials. All three control layouts have matching diagrams.
- **Options → Controls** updates the controller name and help text in all eight game languages. Xbox input restores the game's original Xbox 360 text. Keyboard and mouse input restores the appropriate key legends.
- The companion prepares the alternate textures as resources load. Switching devices requires no menu restart or polling delay.
- Setup recognizes the v1.0.6 companion during upgrades, including installations missing their previous restore point. Run setup again to verify, repair or remove the patch.

## Controller compatibility

DirectInput uses the Sony product ID. XInput uses the active slot reported by Steam Input. A virtual Xbox device can hide the connected PlayStation model. In that case, set `PromptStyle=playstation` under `[CONTROLLER]` in `Bin32/dinput8.ini` and restart the game. This forces PlayStation artwork for all gamepads. Use `auto` to restore automatic selection.

The automated tests covered 220 original Direct3D 9 textures and 40,000 simulated PlayStation-to-Xbox changes. Physical controller switching and end-to-end latency remain unverified.

## Installer SHA-256

```text
9ede1c4291329ccf68e953d4c86f3dd87198199d965cf2588c6ad498323a3005  Elpestis-Patch-v1.0.7-Windows.exe
```

[Controller guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.7/docs/PLAYSTATION.md) · [Settings](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.7/docs/FEATURES.md) · [Build and tests](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.7/docs/BUILD.md) · [Changes since v1.0.6](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/compare/v1.0.6...v1.0.7)
