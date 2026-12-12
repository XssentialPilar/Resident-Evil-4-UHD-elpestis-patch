# Elpestis Patch v1.0.6

Gameplay timing and animation fixes for Resident Evil 4 UHD on Steam (2014 port, app ID 254700).

## Download and install

1. Close the game.
2. Run **Elpestis-Patch-v1.0.6-Windows.exe** and select the installer language.
3. Select the Steam game folder and choose **Install or repair the patch**.
4. Launch Resident Evil 4 from Steam after setup completes.

## Changes

- Ordinary gameplay now tracks elapsed time through rapid changes in frame rate. Frames of up to 100 ms advance the simulation by their measured duration. Longer stalls can recover over subsequent frames when there is enough time within the 100 ms limit.
- Simultaneous animation blends preserve fractional progress when their motion instances map to the same timing slot.
- Menu countdowns and input repeats use their own clock. Room entry events retain the previous transition timing. Pauses and room changes clear pending recovery.

## Retained fixes

- Positional voices fade more gradually behind obstacles. Quiet sources retain enough level to survive rounding in the effects mixer.
- Stereo ambience keeps a diffuse background level while the directional component follows openings. Changes in cover and brief gaps in geometry measurements fade smoothly.
- The audio engine retries rejected ambience updates and recalculates routing after a speaker layout change.
- Gameplay resumes when a menu releases its hold, even if the frame rate changed while it was open. The scheduler tracks each hold independently so nested menus and save dialogs release it at the correct time.
- Supports upgrading older Elpestis installations with or without a restore point. Setup continues to operate offline in 12 languages.

## Requirements

Use the 2014 Steam edition and select its game folder. The installer targets Windows 7 and later. Steam and the game retain their own operating-system and runtime requirements.

Use `SHA256SUMS.txt` to verify the installer download. See the [README](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch#readme) for compatibility, troubleshooting, and removal, and the [build guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/main/docs/BUILD.md) to rebuild the installer from source.
