# Build and verify

## Supported build

Use the original `Bin32/bio4.exe` from the 2014 Steam release (app ID `254700`). All checksums below are SHA-256.

| File | SHA-256 |
| --- | --- |
| Original Steam executable | `19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a` |
| Patched executable | `6edf61f5b52e910e01180d49096b07403c818000d23bf260effe5f4fa970216a` |
| Verified release loader | `65eddb1fd5eb6505f46b191e012e068f1c6f0a34e3947d7d02d29e5c86e70bf1` |
| v1.0.1 Windows installer | `ac0606a71101339204e3efb9468a6564a1c1c962ce4b349d93227045ab57698f` |

The installer contains the patched game executable, a small restoration delta for earlier installs, and the patch's companion DLL. The builder uses the original executable as a local input in a temporary folder. Installation requires the Steam game's data directory and does not depend on the executable currently in the target folder.

## Build the installer

On Windows, install Python 3.10 or later, [Inno Setup 6.7.3](https://github.com/jrsoftware/issrc/releases/tag/is-6_7_3), and the UCRT edition of [LLVM-MinGW 20261020](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261020), which uses Clang 23.1.4. Put LLVM-MinGW's `bin` directory on `PATH` or pass the full path to `i686-w64-mingw32-clang++.exe` with `--clang`.

```powershell
git clone https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch.git
cd Resident-Evil-4-UHD-elpestis-patch
$stockExe = 'D:\SteamLibrary\steamapps\common\Resident Evil 4\Bin32\bio4.exe'
$iscc = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
python tools/build_release.py $stockExe --iscc $iscc
```

Set `$stockExe` to your copy of the original Steam executable. A backup with the original SHA-256 in the table also works. The build reads this file without modifying it.

The command compiles the x86 assembly stubs, C++ models, and companion DLL from the repository and packages them using the installer sources. It checks the resulting engine, DLL, and installer against the published v1.0.1 fingerprints. The installer and `SHA256SUMS.txt` are written to `dist/` after a successful build. A clean checkout, the listed tools, and the original Steam executable are sufficient.

The compiler flags preserve the aspect model's scalar memory accesses and generate the acoustics model without external math calls. The build also pins the loader's link order and timestamps and the installer payload timestamps.

## Verify the release installer

```powershell
Get-FileHash .\dist\Elpestis-Patch-v1.0.1-Windows.exe -Algorithm SHA256
python tests/setup_roundtrip.py .\dist\Elpestis-Patch-v1.0.1-Windows.exe 'D:\SteamLibrary\steamapps\common\Resident Evil 4\Bin32\bio4.exe'
```

The release test uses isolated directories, including a Unicode installation path. It covers installation, verification, and removal in all 12 languages, installing with missing binaries or a missing original backup, overwriting foreign and read-only files, restoring displaced files, repeated operations, and preservation of settings and game data. It checks the published output digests from the table.

## Source layout

| Path | Purpose |
| --- | --- |
| `src/engine/` | Engine patch construction, x86 stubs, aspect ratio and acoustics models |
| `src/options/` | Companion DLL, native menus, localizations, and dynamic audio mixing |
| `src/setup/` | Installer, language files, and installation operations |
| `tools/` | Release build and packaging |
| `tests/` | Installer integration tests and native regression sources |
