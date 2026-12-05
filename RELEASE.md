# Elpestis Patch v1.0.1

Installer update for Resident Evil 4 UHD on Steam (2014 port, app ID 254700).

## Download and install

1. Download **Elpestis-Patch-v1.0.1-Windows.exe** from the release assets.
2. Close the game, run the installer, and select your language.
3. Select the Steam game folder and choose **Install or repair the patch**.
4. Launch Resident Evil 4 from Steam after setup completes.

## Installer changes

- Installs the release's patched executable and DLL over existing versions, including prior patches and other loaders. Creates missing files and the `Bin32` directory as needed.
- Backs up displaced files, verifies replacements by SHA-256, and rolls back file changes if installation fails.
- Supports uninstalling an existing Elpestis installation that has no original executable backup. Setup can reconstruct the stock executable from the matching patched build.
- Keeps the same game features and 12 installer languages as v1.0.0. Setup runs offline and leaves game saves, data, and settings in place.

## Requirements

Use the 2014 Steam edition and select its game folder. The installer targets Windows 7 and later. Steam and the game retain their own operating-system and runtime requirements.

See the [README](https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch#readme) for compatibility, troubleshooting, and removal. Use `SHA256SUMS.txt` to verify the installer download.
