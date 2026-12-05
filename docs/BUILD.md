# Build and verify

## Supported build

Use the original `Bin32/bio4.exe` from the 2014 Steam release (app ID `254700`). All checksums below are SHA-256.

| File | SHA-256 |
| --- | --- |
| Original Steam executable | `19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a` |
| Patched executable | `6edf61f5b52e910e01180d49096b07403c818000d23bf260effe5f4fa970216a` |
| Verified release loader | `65eddb1fd5eb6505f46b191e012e068f1c6f0a34e3947d7d02d29e5c86e70bf1` |

The installer contains the patched game executable, a small restoration delta for earlier installs, and the patch's companion DLL. The builder uses the original executable as a local input in a temporary folder. Installation requires the Steam game's data directory and does not depend on the executable currently in the target folder.

## Build the installer

On Windows, install Python 3.10 or later, [Inno Setup 6.7.3](https://github.com/jrsoftware/issrc/releases/tag/is-6_7_3), and [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw) with `i686-w64-mingw32-clang++` on `PATH`.

```powershell
python tools/build_release.py 'D:\SteamLibrary\steamapps\common\Resident Evil 4\Bin32\bio4.exe' --iscc 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
```

The command produces the installer and `SHA256SUMS.txt` in `dist/`. The build uses the validated x86 COFF objects in `src/engine/verified-objects/` so the engine output can be checked byte for byte. The assembly stubs and C++ models are adjacent to those objects. The loader is compiled from `src/options/`. A source-built loader has its own digest, which setup embeds and checks. To package the exact release loader, pass its file with `--verified-loader`. The builder checks the release digest before using it.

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
