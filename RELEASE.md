# Elpestis Patch v1.0.3

In-game language and subtitle settings for Resident Evil 4 UHD on Steam (2014 port, app ID 254700).

## Download and install

1. Close the game.
2. Run **Elpestis-Patch-v1.0.3-Windows.exe** and select the installer language.
3. Select the Steam game folder and choose **Install or repair the patch**.
4. Launch Resident Evil 4 from Steam after setup completes.

## Changes

- Open **Options → Languages** to choose any of the eight installed game languages. Confirm to apply the selection during the current session. From the main menu this reloads the title screen.
- Toggle the game's native subtitles independently of the selected language. Both preferences are stored in `Bin32/dinput8.ini`.
- Fixes a high-frame-rate stall during room transitions, including the first village entrance.
- Supports upgrading older Elpestis installations with or without a restore point. Setup continues to operate offline in 12 languages.

## Requirements

Use the 2014 Steam edition and select its game folder. The installer targets Windows 7 and later. Steam and the game retain their own operating-system and runtime requirements.

Use `SHA256SUMS.txt` to verify the installer download. See the [README](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch#readme) for compatibility, troubleshooting, and removal, and the [build guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/main/docs/BUILD.md) to rebuild the installer from source.
