"""Exercise the actual release installer against disposable Steam-shaped folders."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from build_release import ORIGINAL_SHA, PATCHED_SHA, RELEASE_LOADER_SHA, SETUP, sha

LANGUAGES = ("en", "es", "fr", "de", "it", "ptbr", "ja", "ko", "zhcn", "zhtw", "ru", "pl")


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
    if loader_hash is None:
        assert not loader.exists()
    else:
        assert sha(loader.read_bytes()) == loader_hash


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installer", type=Path)
    parser.add_argument("stock_exe", type=Path)
    args = parser.parse_args()
    installer = args.installer.resolve()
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
        config.write_bytes(b"[AUDIO]\r\nVolume=72\r\n")
        executable = bin32 / "bio4.exe"
        executable.write_bytes(stock)
        loader = bin32 / "dinput8.dll"
        backup = bin32 / ".elpestis" / "bio4.original"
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

        exercise("verify", result="Stock")
        if backup.exists():
            raise AssertionError("Verification should not create a backup.")
        loader.write_bytes(b"another mod")
        exercise("install", "es", success=False, error="LoaderConflict")
        verify_state(bin32, ORIGINAL_SHA, sha(b"another mod"))
        assert not backup.exists()
        loader.unlink()

        executable.write_bytes(b"unknown version")
        exercise("install", "fr", success=False, error="UnsupportedGame")
        assert executable.read_bytes() == b"unknown version"
        executable.write_bytes(stock)

        for language in LANGUAGES:
            exercise("install", language, directory=bin32, result="Installed")
            verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
            assert backup.read_bytes() == stock
            exercise("verify", language, result="Verified")
            exercise("uninstall", language, result="Removed")
            verify_state(bin32, ORIGINAL_SHA, None)
            print(f"{language}: install, verify and uninstall passed", flush=True)

        exercise("install", result="Installed")
        exercise("install", result="Installed")
        executable.write_bytes(stock)
        exercise("verify", "ja", success=False, error="RepairNeeded")
        exercise("install", result="Installed")
        verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
        loader.unlink()
        exercise("verify", "zhcn", success=False, error="RepairNeeded")
        exercise("install", result="Installed")
        verify_state(bin32, PATCHED_SHA, RELEASE_LOADER_SHA)
        exercise("uninstall", result="Removed")
        exercise("uninstall", result="Removed")
        verify_state(bin32, ORIGINAL_SHA, None)
        assert backup.read_bytes() == stock
        assert marker.read_bytes() == b"game data"
        assert config.read_bytes() == b"[AUDIO]\r\nVolume=72\r\n"
        assert not list(bin32.rglob("elp*.tmp"))
        print("Conflicts, repair, repeated operations and file preservation passed.")


if __name__ == "__main__":
    main()
