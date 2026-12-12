# Elpestis Patch v1.0.8

**This update fixes a crash when moving the right stick.** It affects the shared controller path and can occur even when the extra dead zone is left at its default setting. The fix preserves the direction flags and analog values for both axes.

## Install or update

1. Close Resident Evil 4 UHD and download [Elpestis-Patch-v1.0.8-Windows.exe](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.8/Elpestis-Patch-v1.0.8-Windows.exe).
2. Select the game folder containing `BIO4` and `Bin32`.
3. Choose **Install or repair the patch**. You can upgrade from either v1.0.7 build without uninstalling. Keep `Bin32/.elpestis` for recovery.

The same offline Windows installer includes 12 languages, PlayStation prompts, the controller runtime and the existing audio, display and timing improvements. Run it again to verify or remove the patch.

## Verification

- The right-stick regression test checks 262,144 cases across both axes, two thresholds and both dead-zone settings.
- Setup tests cover all 12 languages and upgrades from v1.0.6 and both v1.0.7 builds with and without restore points.
- Automated tests do not establish compatibility with every physical controller, adapter or Bluetooth driver.

## Installer SHA-256

```text
db22694003521320c68c21c013ce817eb1714e87245734d895eb1bfdf66c6691  Elpestis-Patch-v1.0.8-Windows.exe
```

[Controller guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.8/docs/CONTROLLERS.md) · [Settings](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.8/docs/FEATURES.md) · [Source code](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/tree/v1.0.8) · [Build and test instructions](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.8/docs/BUILD.md)
