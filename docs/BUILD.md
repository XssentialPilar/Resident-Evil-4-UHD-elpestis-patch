# Build and verify v1.0.3

## Supported build

Use the original `Bin32/bio4.exe` from the 2014 Steam release (app ID `254700`). All checksums below are SHA-256.

| File | SHA-256 |
| --- | --- |
| Original Steam executable | `19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a` |
| Patched executable | `39a1335074b5d9dcec5ff65fa0735785fde29827bc6f258802852a1f292fb902` |
| Verified release loader | `36684f10866d2eeb5f3553ea7cf55d1ff88a907f6d020acf74f8bfe726efc832` |
| v1.0.3 Windows installer | `5e993c6300bebfbc5677bdf0c8431d24213a032925f3ab755e98df2cff009d72` |

The installer contains the patched game executable, a small restoration delta for earlier installs, and the patch's companion DLL. The builder uses your original executable as a local input in a temporary folder. Installation requires the Steam game's data directory and accepts a destination with missing or previously patched binaries.

## Build the installer

On Windows, install Python 3.10 or later, [Inno Setup 6.7.3](https://github.com/jrsoftware/issrc/releases/tag/is-6_7_3), and the UCRT edition of [LLVM-MinGW 20261020](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261020), which uses Clang 23.1.4. Put LLVM-MinGW's `bin` directory on `PATH` or pass the full path to `i686-w64-mingw32-clang++.exe` with `--clang`.

Set `$stockExe` to a copy of the original executable with the first SHA-256 in the table. If your game is already patched, look for the original backup in `Bin32/.elpestis/backups` and verify its hash. The original can have a `.bak` extension. Set `$iscc` to your Inno Setup compiler path.

```powershell
git clone https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch.git
cd Resident-Evil-4-UHD-elpestis-patch
$stockExe = 'C:\Path\To\Original\bio4.exe'
$iscc = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
Get-FileHash -LiteralPath $stockExe -Algorithm SHA256
python tools/build_release.py $stockExe --iscc $iscc
```

The command compiles the x86 assembly stubs, C++ models, and companion DLL from the repository and packages them using the installer sources. It checks the resulting engine, DLL, and installer against the v1.0.3 fingerprints. The installer and `SHA256SUMS.txt` are written to `dist/` after a successful build. The `v1.0.3` tag identifies the source snapshot used for the published installer.

The compiler flags preserve the aspect model's scalar memory accesses and generate the acoustics model without external math calls. The build also pins the loader's link order and timestamps and the installer payload timestamps.

## Verify the release installer

```powershell
Get-FileHash .\dist\Elpestis-Patch-v1.0.3-Windows.exe -Algorithm SHA256
python tests/setup_roundtrip.py .\dist\Elpestis-Patch-v1.0.3-Windows.exe $stockExe
```

The release test verifies the installer, engine, and companion DLL digests. It uses isolated directories, including a Unicode installation path, to check all 12 installer languages, installation with missing binaries or a missing original backup, overwriting foreign and read-only files, restoring displaced files, and repeated operations. It also checks game data and language, subtitle, and audio settings.

## Native regression tests

Use the same x86 compiler as the installer build. The frame pacing, monitor, aspect, and options tests take the **patched executable** from the checksum table as their argument. The acoustics test runs with synthetic scenes and requires no executable input.

| Test | Compilation inputs | Additional flags |
| --- | --- | --- |
| `tests/frame-pacing.cpp` | Test source | `-std=c++20 -municode` |
| `tests/monitor.cpp` | Test source | `-std=c++20 -municode` |
| `tests/aspect.cpp` | Test source and `src/engine/aspect-model.cpp` | `-std=c++20 -municode -Isrc/engine -fno-slp-vectorize` |
| `tests/acoustics.cpp` | Test source and `src/engine/acoustics-model.cpp` | `-std=c++17 -Isrc/engine -fno-math-errno` |
| `tests/options.cpp` | Test source and the `LOADER_SOURCES` in `tools/build_release.py`, excluding `dinput8.cpp` | `-std=c++17 -municode -Isrc/options` |

## Source layout

| Path | Purpose |
| --- | --- |
| `src/engine/` | Engine patch construction, x86 stubs, aspect ratio and acoustics models |
| `src/options/` | Companion DLL, native menus, localizations, and dynamic audio mixing |
| `src/setup/` | Installer, language files, and installation operations |
| `tools/` | Release build and packaging |
| `tests/` | Installer integration tests and native regression sources |
