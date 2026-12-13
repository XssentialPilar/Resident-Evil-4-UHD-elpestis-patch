# Elpestis Patch v1.0.9

## Controller prompts and menu stability

- **Controls** now shows the last active gamepad's diagram for layouts I, II and III across all eight game languages. Moving the mouse changes the key hints while keeping the selected pad's diagram. Use an Xbox pad to restore the Xbox layout.
- **Options and Brightness** now update the confirm and back icons when you switch between keyboard and controller.
- **Language changes** at the title screen skip the confirmation sound during the reload. The mixer now stops checking sounds that the game is releasing, fixing a menu crash.
- **Startup** retries a failed texture or shader operation once and records both results in `Bin32/elpestis-startup.log`. This helps diagnose early exits. The cause of the separate exit with code 1 remains unconfirmed.

## Install or update

1. Close Resident Evil 4 UHD and download [Elpestis-Patch-v1.0.9-Windows.exe](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/releases/download/v1.0.9/Elpestis-Patch-v1.0.9-Windows.exe).
2. Select the game folder containing `BIO4` and `Bin32`.
3. Choose **Install or repair the patch**. You can upgrade from v1.0.8 or either v1.0.7 build without uninstalling. Keep `Bin32/.elpestis` for recovery.

The same offline Windows installer includes 12 languages, PlayStation prompts, the controller runtime and the existing audio, display and timing improvements. Run it again to verify or remove the patch.

## Verification

- Automated tests cover 220 controller textures, 40,000 simulated switches, concurrent sound release and startup error recovery.
- The right-stick regression test checks 262,144 cases across both axes, two thresholds and both dead-zone settings.
- Setup tests cover all 12 languages and upgrades from v1.0.6, both v1.0.7 builds and v1.0.8 with and without restore points.
- The final installer has not been tested in live gameplay with a physical controller. If a mapper presents only a virtual Xbox pad, see the [prompt guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.9/docs/PLAYSTATION.md).

## Installer SHA-256

```text
8a1195027ad9ccecdd736b66c926ffed86e95c4776bdfecabf9fb3c3eab9e3a5  Elpestis-Patch-v1.0.9-Windows.exe
```

[Controller guide](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.9/docs/CONTROLLERS.md) · [Settings](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.9/docs/FEATURES.md) · [Source code](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/tree/v1.0.9) · [Build and test instructions](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch/blob/v1.0.9/docs/BUILD.md)
