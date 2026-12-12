# Build and verify v1.0.7

## Supported build

Use the original `Bin32/bio4.exe` from the 2014 Steam release (app ID `254700`). All checksums below are SHA-256.

| File | SHA-256 |
| --- | --- |
| Original Steam executable | `19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a` |
| Patched executable | `11366d510606648a92caeb3cb27a8216fdc011f60ec3908f67a2a32d0ea8efbd` |
| Verified release loader | `75b861d1cc9b6746d7bd9f6acddbe9a3be9153f42e0bf0450963eb89235421a1` |
| v1.0.7 Windows installer | `9ede1c4291329ccf68e953d4c86f3dd87198199d965cf2588c6ad498323a3005` |

The installer contains the patched game executable, a small restoration delta for earlier installs, and the patch's companion DLL. The builder uses your original executable as a local input in a temporary folder. Installation requires the Steam game's data directory and accepts a destination with missing or previously patched binaries.

## Build the installer

On Windows, install Python 3.10 or later, [Inno Setup 6.7.3](https://github.com/jrsoftware/issrc/releases/tag/is-6_7_3), and the UCRT edition of [LLVM-MinGW 20261020](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261020), which uses Clang 23.1.4. Put LLVM-MinGW's `bin` directory on `PATH` or pass the full path to `i686-w64-mingw32-clang++.exe` with `--clang`.

Set `$stockExe` to a copy of the original executable with the first SHA-256 in the table. If your game is already patched, look for the original backup in `Bin32/.elpestis/backups` and verify its hash. The original can have a `.bak` extension. Set `$iscc` to your Inno Setup compiler path.

```powershell
git clone https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch.git
cd Resident-Evil-4-UHD-elpestis-patch
git switch --detach v1.0.7
$stockExe = 'C:\Path\To\Original\bio4.exe'
$iscc = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
Get-FileHash -LiteralPath $stockExe -Algorithm SHA256
python tools/build_release.py $stockExe --iscc $iscc
```

The command compiles the x86 assembly stubs, C++ models, and companion DLL from the repository and packages them using the installer sources. It checks the resulting engine, DLL, and installer against the fingerprints above. The installer and `SHA256SUMS.txt` are written to `dist/` after a successful build.

The release builder reads the lossless prompt atlas and its measured coordinates directly from `src/prompts/`. It generates the C++ include in the temporary build folder. Rebuilding the installer does not require the HD Project archive, Pillow or a controller. See [PlayStation prompts](PLAYSTATION.md) to regenerate the atlas and exercise the Direct3D 9 test.

The compiler flags preserve the aspect model's scalar memory accesses and generate the acoustics model without external math calls. The build also pins the loader's link order and timestamps and the installer payload timestamps.

## Verify the release installer

```powershell
Get-FileHash .\dist\Elpestis-Patch-v1.0.7-Windows.exe -Algorithm SHA256
python tests/setup_roundtrip.py .\dist\Elpestis-Patch-v1.0.7-Windows.exe $stockExe
```

To also verify upgrades from the previous release, append `--previous .\dist\Elpestis-Patch-v1.0.6-Windows.exe` to the test command. The test checks both an intact restore point and a missing backup.

The release test checks this guide's checksum table against the builder, then verifies the installer, engine, and companion DLL digests. It uses isolated directories, including a Unicode installation path, to check all 12 installer languages, installation with missing binaries or a missing original backup, overwriting foreign and read-only files, restoring displaced files, and repeated operations. It also checks game data and language, subtitle, and audio settings.

## Native regression tests

Use the same x86 compiler as the installer build. The frame pacing, monitor, aspect, and options tests take the **patched executable** from the checksum table as their argument. The acoustics test runs with synthetic scenes and requires no executable input.

| Test | Compilation inputs | Additional flags |
| --- | --- | --- |
| `tests/frame-pacing.cpp` | Test source | `-std=c++20 -municode` |
| `tests/monitor.cpp` | Test source | `-std=c++20 -municode` |
| `tests/aspect.cpp` | Test source and `src/engine/aspect-model.cpp` | `-std=c++20 -municode -Isrc/engine -fno-slp-vectorize` |
| `tests/acoustics.cpp` | Test source and `src/engine/acoustics-model.cpp` | `-std=c++17 -Isrc/engine -fno-math-errno` |
| `tests/options.cpp` | Test source and the `LOADER_SOURCES` in `tools/build_release.py`, excluding `dinput8.cpp` | `-std=c++17 -municode -Isrc/options -Idist/test -DELP_PS_PROMPTS -lbcrypt` |

For the options test generate the same include used in the installer build, then compile the sources with the PlayStation feature enabled.

```powershell
New-Item -ItemType Directory -Force dist/test
python -c "from tools.build_release import ROOT, write_prompt_data as emit; p=ROOT/'src/prompts'; emit(p/'atlas-layout.inc',p/'atlas.png',ROOT/'dist/test/ps-data.inc')"
$inputs = python -c "from tools.build_release import LOADER_SOURCES as names; [print('src/options/'+n) for n in names if n != 'dinput8.cpp']"
i686-w64-mingw32-clang++ -O2 -static -std=c++17 -municode -Isrc/options -Idist/test -DELP_PS_PROMPTS tests/options.cpp $inputs -lbcrypt -o dist/test/options.exe
& ./dist/test/options.exe 'C:\Path\To\Patched\bio4.exe'
```

The frame test runs the patched x86 routines with synthetic elapsed times. Its variable-rate profiles end during the oscillation so a stable recovery period cannot hide sustained slow motion. It also checks simultaneous animation blends, room entry timing, menu timers, and input repeat. A live gameplay test is still needed to evaluate how stutters look and feel.

## Source layout

| Path | Purpose |
| --- | --- |
| `src/engine/` | Engine patch construction, x86 stubs, aspect ratio and acoustics models |
| `src/options/` | Companion DLL, native menus, localizations, and dynamic audio mixing |
| `src/prompts/` | Controller artwork, region coordinates, source fingerprints and extraction recipes |
| `src/setup/` | Installer, language files, and installation operations |
| `tools/` | Release build and packaging |
| `tests/` | Installer integration tests and native regression sources |
