# Elpestis Patch v1.0.6

Gameplay timing and animation fixes for Resident Evil 4 UHD on Steam (2014 port, app ID 254700).

## Download and install

1. Close the game.
2. Run **Elpestis-Patch-v1.0.6-Windows.exe** and select the installer language.
3. Select the Steam game folder and choose **Install or repair the patch**.
4. Launch Resident Evil 4 from Steam after setup completes.

## Timing and animation

- Ordinary gameplay now tracks elapsed time through rapid changes in frame rate. Frames of up to 100 ms advance the simulation by their measured duration. Longer stalls can recover over subsequent frames when there is enough time within the 100 ms limit.
- Simultaneous animation blends preserve fractional progress when their motion instances map to the same timing slot.
- Menu countdowns and input repeats use their own clock. Room entry events retain the previous transition timing. Pauses and room changes clear pending recovery.

In a synthetic 20-second test alternating one 85 ms frame with three 5 ms frames, v1.0.5 advanced 12.182 seconds. This build advanced 20.000 seconds. [See the test conditions and limits](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.6/docs/FEATURES.md#frame-time-results).

## Other fixes since v1.0.3

- Positional voices fade more gradually behind obstacles. Quiet sources retain enough level to survive rounding in the effects mixer.
- Stereo ambience keeps a diffuse background level while the directional component follows openings. Changes in cover and brief gaps in geometry measurements fade smoothly.
- The audio engine retries rejected ambience updates and recalculates routing after a speaker layout change.
- Gameplay resumes when a menu releases its hold, even if the frame rate changed while it was open. The scheduler tracks each hold independently so nested menus and save dialogs release it at the correct time.
- Supports upgrading older Elpestis installations with or without a restore point. Setup continues to operate offline in 12 languages.

## Requirements

Use the 2014 Steam edition and select its game folder. The installer targets Windows 7 and later. Steam and the game retain their own operating-system and runtime requirements.

Setup replaces `Bin32/bio4.exe` and `Bin32/dinput8.dll`. Check compatibility if another mod uses either file. Your saved games and settings stay in place. Run setup again to verify, repair, or remove the patch.

**Installer SHA-256**

```text
a187f260bf5de2fe233d9ad0dcde7f4e5f6cdf82e0ae4c556c46ecfbc3ec9b63
```

[Settings guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.6/docs/FEATURES.md) · [Build and test](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.6/docs/BUILD.md) · [Changes since v1.0.3](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/compare/v1.0.3...v1.0.6)
