"""Exercise the actual release installer against disposable Steam-shaped folders."""

import argparse
import ctypes
from ctypes import wintypes
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from build_release import INSTALLER, ORIGINAL_SHA, PATCHED_SHA, RELEASE_INSTALLER_SHA, RELEASE_LOADER_SHA, SDL_SHA, SDL_LICENSE_SHA, SETUP, sha

LANGUAGES = ("en", "es", "fr", "de", "it", "ptbr", "ja", "ko", "zhcn", "zhtw", "ru", "pl")


def verify_documented_checksums():
    guide = (Path(__file__).resolve().parents[1] / "docs" / "BUILD.md").read_text(encoding="utf-8")
    version = INSTALLER.removeprefix("Elpestis-Patch-").removesuffix("-Windows")
    for label, digest in (
        ("Original Steam executable", ORIGINAL_SHA),
        ("Patched executable", PATCHED_SHA),
        ("Verified release loader", RELEASE_LOADER_SHA),
        ("SDL x86 runtime", SDL_SHA),
        ("SDL license", SDL_LICENSE_SHA),
        (f"{version} Windows installer", RELEASE_INSTALLER_SHA),
    ):
        assert f"| {label} | `{digest}` |" in guide, f"Update docs/BUILD.md for {label}"


def localized_messages():
    expected = set()
    catalogs = {language: {} for language in LANGUAGES}
    for line in (SETUP / "Messages.iss").read_text(encoding="utf-8-sig").splitlines():
        if "=" not in line:
            continue
        qualified_name, value = line.split("=", 1)
        language, name = qualified_name.split(".", 1)
        assert value and name not in catalogs[language], qualified_name
        catalogs[language][name] = value
        expected.add(name)
    for language, catalog in catalogs.items():
        assert catalog.keys() == expected, language
    return catalogs


def run(installer, directory, language, action, log, success=True):
    completed = subprocess.run(
        [
            str(installer), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART",
            "/CURRENTUSER", f"/LANG={language}", f"/DIR={directory}",
            f"/ELPESTISOP={action}", f"/LOG={log}",
        ],
        timeout=45,
    )
    # The setup loader can return just before the cleanup process closes the log.
    for _ in range(20):
        if log.exists() and b"Log closed" in log.read_bytes():
            break
        time.sleep(0.05)
    report = log.read_text(encoding="utf-8-sig", errors="replace")
    assert (completed.returncode == 0) == success, report
    return report


def verify_state(folder, game_hash, loader_hash):
    assert sha((folder / "bio4.exe").read_bytes()) == game_hash
    loader = folder / "dinput8.dll"
    for name, digest in (("Elpestis-SDL3.dll", SDL_SHA), ("Elpestis-SDL3-LICENSE.txt", SDL_LICENSE_SHA)):
        if loader_hash == RELEASE_LOADER_SHA:
            assert sha((folder / name).read_bytes()) == digest
        elif loader_hash is None:
            assert not (folder / name).exists()
    if loader_hash is None:
        assert not loader.exists()
    else:
        assert sha(loader.read_bytes()) == loader_hash


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installer", type=Path)
    parser.add_argument("stock_exe", type=Path)
    parser.add_argument("--previous", type=Path, help="Optional official v1.0.6 installer for upgrade tests")
    parser.add_argument("--original107", type=Path, help="First v1.0.7 installer for in-place upgrades")
    parser.add_argument("--refreshed107", type=Path, help="Updated v1.0.7 installer with SDL")
    parser.add_argument("--stable108", type=Path, help="Official v1.0.8 installer for in-place upgrades")
    args = parser.parse_args()
    installer = args.installer.resolve()
    verify_documented_checksums()
    assert sha(installer.read_bytes()) == RELEASE_INSTALLER_SHA
    stock = args.stock_exe.read_bytes()
    assert sha(stock) == ORIGINAL_SHA
    catalogs = localized_messages()

    with tempfile.TemporaryDirectory(prefix="elpestis-setup-test-") as temp:
        scratch = Path(temp)
        game = scratch / "Resident Evil 4 — Prueba 日本"
        bin32 = game / "Bin32"
        bin32.mkdir(parents=True)
        marker = game / "BIO4" / "preserve.me"
        marker.parent.mkdir()
        marker.write_bytes(b"game data")
        config = bin32 / "dinput8.ini"
        saved_settings = b"[AUDIO]\r\nVolume=72\r\n\r\n[LANGUAGE]\r\nGameLanguage=5\r\nSubtitles=0\r\n"
        config.write_bytes(saved_settings)
        executable = bin32 / "bio4.exe"
        executable.write_bytes(stock)
        loader = bin32 / "dinput8.dll"
        patch_dir = bin32 / ".elpestis"
        backups = patch_dir / "backups"
        stock_backup = backups / (ORIGINAL_SHA + ".bak")
        restore_point = patch_dir / "restore-point.txt"
        log_index = 0

        def exercise(action, language="en", success=True, directory=game, result=None, error=None):
            nonlocal log_index
            log_index += 1
            log = scratch / f"setup-{log_index}.log"
            report = run(installer, directory, language, action, log, success)
            if result:
                assert f"Elpestis result: {result}" in report, report
                assert f", locale {language}" in report, report
            if error:
                assert f"Elpestis error: {catalogs[language][error]}" in report, report

        for previous, expected_setup, expected_loader in (
            (args.stable108, "db22694003521320c68c21c013ce817eb1714e87245734d895eb1bfdf66c6691",
             "cf185abeab16d03f142ca5bbc7699724ac4fab7f58bd989a1a779c583d34980e"),
            (args.previous, "a187f260bf5de2fe233d9ad0dcde7f4e5f6cdf82e0ae4c556c46ecfbc3ec9b63",
             "01cfe8f472e2812ee92a9cb77d46a312611d1c4748466712c977e80cc8f0e4bd"),
            (args.refreshed107, "ff05b05e2abbf9ef62ac45906d720f1fa52778e28e284359d974a1e3ddbd5bb2",
             "ae7eac967eb4f8597030b3218c89d2f97f3057adb67a05cc792963eed2910839"),
            (args.original107, "9ede1c4291329ccf68e953d4c86f3dd87198199d965cf2588c6ad498323a3005",
             "75b861d1cc9b6746d7bd9f6acddbe9a3be9153f42e0bf0450963eb89235421a1"),
        ):
            if not previous:
                continue
            older = previous.resolve()
            assert sha(older.read_bytes()) == expected_setup
            for legacy in (False, True):
                folder = scratch / expected_setup[:12] / ("Legacy" if legacy else "Upgrade")
                (folder / "BIO4").mkdir(parents=True)
                target = folder / "Bin32"
                target.mkdir()
                (target / "bio4.exe").write_bytes(stock)
                (target / "dinput8.ini").write_bytes(saved_settings)
                run(older, folder, "en", "install", scratch / f"previous-{legacy}.log")
                verify_state(target, PATCHED_SHA, expected_loader)
                if legacy:
                    (target / ".elpestis").rename(folder / "missing-backup")
                exercise("install", "es", directory=folder, result="Installed")
                verify_state(target, PATCHED_SHA, RELEASE_LOADER_SHA)
                exercise("uninstall", "es", directory=folder, result="Removed")
                verify_state(target, ORIGINAL_SHA, None)
                assert (target / "dinput8.ini").read_bytes() == saved_settings
            print(f"{older.stem} ({expected_setup[:12]}) upgrades passed with and without a restore point", flush=True)

        exercise("verify", result="Stock")
        assert not patch_dir.exists(), "Verification should not create a backup."

        for language in LANGUAGES:
            exercise("install", language, directory=bin32, result="Installed")
            verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
            assert stock_backup.read_bytes() == stock
            exercise("verify", language, result="Verified")
            exercise("uninstall", language, result="Removed")
            verify_state(bin32, ORIGINAL_SHA, None)
            print(f"{language}: install, verify and uninstall passed", flush=True)

        exercise("install", result="Installed")
        exercise("install", result="Installed")
        patched = executable.read_bytes()
        patched_loader = loader.read_bytes()
        for name in ("Elpestis-SDL3.dll", "Elpestis-SDL3-LICENSE.txt"):
            (bin32 / name).write_bytes(b"broken")
            exercise("verify", "es", success=False, error="RepairNeeded")
            exercise("install", "es", result="Installed")
            verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
        executable.write_bytes(stock)
        exercise("verify", "ja", success=False, error="RepairNeeded")
        exercise("install", result="Installed")
        verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
        loader.unlink()
        exercise("verify", "zhcn", success=False, error="RepairNeeded")
        exercise("install", result="Installed")
        verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
        exercise("uninstall", result="Removed")
        exercise("uninstall", result="NoPatch")
        verify_state(bin32, ORIGINAL_SHA, None)
        assert stock_backup.read_bytes() == stock

        # Legacy/manual install already patched, without any original backup.
        prepatched = scratch / "Prepatched" / "Bin32"
        prepatched.mkdir(parents=True)
        (prepatched.parent / "BIO4").mkdir()
        (prepatched / "bio4.exe").write_bytes(patched)
        (prepatched / "dinput8.dll").write_bytes(patched_loader)
        exercise("install", "es", directory=prepatched, result="Installed")
        verify_state(prepatched, PATCHED_SHA, RELEASE_LOADER_SHA)
        assert (prepatched / ".elpestis" / "backups" / (ORIGINAL_SHA + ".bak")).read_bytes() == stock
        exercise("uninstall", "es", directory=prepatched, result="Removed")
        verify_state(prepatched, ORIGINAL_SHA, None)

        # Override both conflicting files, even when one was marked read-only.
        foreign_exe = b"another executable"
        foreign_dll = b"another mod loader"
        executable.write_bytes(foreign_exe)
        loader.write_bytes(foreign_dll)
        displaced = {"Elpestis-SDL3.dll": b"other library", "Elpestis-SDL3-LICENSE.txt": b"other license"}
        for name, data in displaced.items():
            (bin32 / name).write_bytes(data)
        loader.chmod(stat.S_IREAD)
        exercise("install", "pl", result="Installed")
        verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
        exercise("uninstall", "pl", result="Removed")
        verify_state(bin32, sha(foreign_exe), sha(foreign_dll))
        for name, data in displaced.items():
            assert (bin32 / name).read_bytes() == data
        assert not loader.stat().st_mode & stat.S_IWRITE
        loader.chmod(stat.S_IREAD | stat.S_IWRITE)

        # Existing save data stays in place even when the game binaries are missing.
        empty = scratch / "Missing binaries"
        (empty / "BIO4").mkdir(parents=True)
        exercise("install", "zhcn", directory=empty, result="Installed")
        verify_state(empty / "Bin32", PATCHED_SHA, RELEASE_LOADER_SHA)
        exercise("uninstall", "zhcn", directory=empty, result="Removed")
        assert not (empty / "Bin32" / "bio4.exe").exists()
        assert not (empty / "Bin32" / "dinput8.dll").exists()

        # A failed write cannot remove a different loader or a locked executable.
        create_file = ctypes.windll.kernel32.CreateFileW
        create_file.argtypes = [
            wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID,
            wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE,
        ]
        create_file.restype = wintypes.HANDLE
        close_handle = ctypes.windll.kernel32.CloseHandle
        close_handle.argtypes = [wintypes.HANDLE]
        handle = create_file(str(executable), 0x80000000, 0, None, 3, 0, None)
        assert handle and handle != ctypes.c_void_p(-1).value
        try:
            exercise("install", "es", success=False, error="FilesInUse")
        finally:
            close_handle(handle)
        verify_state(bin32, sha(foreign_exe), sha(foreign_dll))

        # Restore-point damage must not block a new install.
        restore_point.write_bytes(b"damaged restore point")
        exercise("install", "fr", result="Installed")
        exercise("uninstall", "fr", result="Removed")
        verify_state(bin32, sha(foreign_exe), sha(foreign_dll))
        assert marker.read_bytes() == b"game data"
        assert config.read_bytes() == saved_settings
        assert not list(bin32.rglob("elp*.tmp"))
        print("Overwrite, missing binaries, legacy install, repair, and file preservation passed.")


if __name__ == "__main__":
    main()
