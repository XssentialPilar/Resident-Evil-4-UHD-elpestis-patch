"""Build the self-contained Windows installer from the user's Steam executable."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / "src" / "engine"
SETUP = ROOT / "src" / "setup"
ORIGINAL_SHA = "19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a"
PATCHED_SHA = "6edf61f5b52e910e01180d49096b07403c818000d23bf260effe5f4fa970216a"
RELEASE_LOADER_SHA = "65eddb1fd5eb6505f46b191e012e068f1c6f0a34e3947d7d02d29e5c86e70bf1"
INSTALLER = "Elpestis-Patch-v1.0.1-Windows"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def build_delta(stock, patched):
    if len(stock) != len(patched):
        raise ValueError("The patched image must preserve the original file length.")

    records = []
    start = None
    for offset, (original, replacement) in enumerate(zip(stock, patched)):
        if original != replacement:
            if start is None:
                start = offset
        elif start is not None:
            records.append((start, patched[start:offset]))
            start = None
    if start is not None:
        records.append((start, patched[start:]))

    delta = bytearray(struct.pack("<8sii", b"ELPDEL01", len(stock), len(records)))
    for offset, replacement in records:
        delta.extend(struct.pack("<ii", offset, len(replacement)))
        delta.extend(replacement)
    return delta


def build_engine(stock, work):
    sys.path.insert(0, str(ENGINE))
    from acoustics_patch import make

    (work / "bio4.steam-original.exe").write_bytes(stock)
    for stub in (ENGINE / "verified-objects").glob("*.obj"):
        shutil.copyfile(stub, work / stub.name)
    _, patched = make(work)
    if sha(patched) != PATCHED_SHA:
        raise ValueError("The patch build did not reproduce the validated engine image.")
    (work / "bio4.payload").write_bytes(patched)
    (work / "engine.restore").write_bytes(build_delta(patched, stock))
    print(f"Verified engine payload: {len(patched):,} bytes", flush=True)


def build_loader(args, work):
    loader = work / "elpestis.dll"
    if args.verified_loader:
        data = args.verified_loader.read_bytes()
        if sha(data) != RELEASE_LOADER_SHA:
            raise ValueError("The supplied loader does not match the release fingerprint.")
        loader.write_bytes(data)
        return RELEASE_LOADER_SHA

    source = ROOT / "src" / "options"
    inputs = sorted(source.glob("*.cpp")) + [source / "extras-hooks.S"]
    subprocess.run(
        [
            args.clang, "-std=c++17", "-shared", "-static", "-O2", "-Wall", "-Wextra",
            "-Werror", "-Wl,--kill-at", *map(str, inputs), "-o", str(loader),
        ],
        check=True,
    )
    return sha(loader.read_bytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock_exe", type=Path, help="Unmodified Steam Bin32/bio4.exe.")
    parser.add_argument("--iscc", required=True, help="Path to Inno Setup 6.7.3 ISCC.exe.")
    parser.add_argument("--clang", default="i686-w64-mingw32-clang++")
    parser.add_argument("--verified-loader", type=Path, help="Use the validated release loader.")
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    args = parser.parse_args()

    stock = args.stock_exe.read_bytes()
    if sha(stock) != ORIGINAL_SHA:
        parser.error("The input executable does not match the supported Steam build.")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="elpestis-build-") as temp:
        work = Path(temp)
        build_engine(stock, work)
        loader_sha = build_loader(args, work)

        # ISCC requires a UTF-8 BOM for multilingual script includes.
        script_dir = work / "setup"
        shutil.copytree(SETUP, script_dir)
        messages = script_dir / "Messages.iss"
        messages.write_text(messages.read_text(encoding="utf-8-sig"), encoding="utf-8-sig")
        subprocess.run(
            [
                args.iscc, "/Qp", f"/O{output}", f"/F{INSTALLER}",
                f"/DPayloadDir={work}", f"/DOriginalSha={ORIGINAL_SHA}",
                f"/DPatchedSha={PATCHED_SHA}", f"/DLoaderSha={loader_sha}",
                str(script_dir / "Elpestis.iss"),
            ],
            check=True,
            env=os.environ.copy(),
        )

    installer = output / (INSTALLER + ".exe")
    checksum = sha(installer.read_bytes())
    (output / "SHA256SUMS.txt").write_text(f"{checksum}  {installer.name}\n", encoding="ascii")
    print(f"{checksum}  {installer}")


if __name__ == "__main__":
    main()
