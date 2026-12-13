"""Rebuild the Elpestis Patch engine, companion DLL and Windows installer."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

if __package__:
    from .controller_runtime import prepare
else:
    from controller_runtime import prepare

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / "src" / "engine"
SETUP = ROOT / "src" / "setup"
ORIGINAL_SHA = "19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a"
PATCHED_SHA = "11366d510606648a92caeb3cb27a8216fdc011f60ec3908f67a2a32d0ea8efbd"
RELEASE_LOADER_SHA = "f16531af6768ca8b1b564c783cd205ce04edd5c812a87cee235b069968b0a909"
RELEASE_LOADER_EPOCH = "1796444644"
RELEASE_PAYLOAD_EPOCH = 1796451248
SDL_SHA = "2aee8bc9b9dc4fdb00890013ab872dbdd4f04c2c474f9d6f96c116835d0d6ef8"
SDL_LICENSE_SHA = "1c040b8271b37e5076359f8fd54240e371114112924d2df81ef87c7d6a1dfdfd"
RELEASE_INSTALLER_SHA = "8a1195027ad9ccecdd736b66c926ffed86e95c4776bdfecabf9fb3c3eab9e3a5"
INSTALLER = "Elpestis-Patch-v1.0.9-Windows"
ENGINE_MODELS = {
    "aspect-model.cpp": "-fno-slp-vectorize",
    "acoustics-model.cpp": "-fno-math-errno",
}
# Object order and the DLL's link name affect the release image.
LOADER_SOURCES = (
    "dinput8.cpp",
    "extras.cpp",
    "extras-locales.cpp",
    "extras-hooks.S",
    "volume.cpp",
    "native-options.cpp",
    "language-options.cpp",
    "ps-prompts.cpp",
)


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


def build_engine(stock, work, clang):
    sys.path.insert(0, str(ENGINE))
    from acoustics_patch import make
    from transition_patch import apply

    (work / "bio4.steam-original.exe").write_bytes(stock)
    for stub in sorted(ENGINE.glob("*.S")):
        subprocess.run(
            [clang, "-c", "-x", "assembler", str(stub), "-o", str(work / (stub.stem + ".obj"))],
            check=True,
        )
    for name, model_flag in ENGINE_MODELS.items():
        source = ENGINE / name
        subprocess.run(
            [
                clang, "-std=c++17", "-O2", model_flag, "-c", str(source),
                "-o", str(work / (source.stem + ".obj")),
            ],
            check=True,
        )
    _, baseline = make(work)
    patched = apply(baseline, (work / "transition-time.obj").read_bytes())
    if sha(patched) != PATCHED_SHA:
        raise ValueError("The engine does not match the release. Use the toolchain in docs/BUILD.md.")
    (work / "bio4.payload").write_bytes(patched)
    (work / "engine.restore").write_bytes(build_delta(patched, stock))
    print(f"Verified engine payload: {len(patched):,} bytes", flush=True)


def write_prompt_data(layout, png, output):
    # The indexed layout and lossless artwork are the two ready-to-build inputs.
    with output.open("w", encoding="ascii", newline="\n") as f:
        f.write(layout.read_text(encoding="ascii"))
        print("constexpr unsigned char atlasPng[] = {", file=f)
        payload = png.read_bytes()
        for i in range(0, len(payload), 32):
            print(",".join(map(str, payload[i:i+32])) + ",", file=f)
        print("};", file=f)


def build_loader(args, work):
    prepare(args.cache, work)
    for name, expected in (("Elpestis-SDL3.dll", SDL_SHA), ("Elpestis-SDL3-LICENSE.txt", SDL_LICENSE_SHA)):
        if sha((work / name).read_bytes()) != expected:
            raise ValueError(f"Unexpected SDL payload for {name}")
    source = ROOT / "src" / "options"
    libs = [source / "ps-haptics.cpp", "-lole32", "-lsetupapi", "-luuid", "-lksguid", "-lcomctl32"]
    flags = [args.clang, "-std=c++17", "-static", "-O2", "-Wall", "-Wextra", "-Werror",
             "-I", work / "include", "-I", work]
    if args.test_controllers:
        test = work / "virtual.exe"
        subprocess.run([*flags, ROOT / "tests/ps-hid.cpp", *libs, "-o", test], check=True)
        subprocess.run([test], check=True)
    loader = work / "elpestis.dll"
    if args.verified_loader:
        data = args.verified_loader.read_bytes()
        if sha(data) != RELEASE_LOADER_SHA:
            raise ValueError("The supplied loader does not match the release fingerprint.")
        loader.write_bytes(data)
        return RELEASE_LOADER_SHA

    assets = ROOT / "src" / "prompts"
    write_prompt_data(assets / "atlas-layout.inc", assets / "atlas.png", work / "ps-data.inc")
    inputs = [source / name for name in (*LOADER_SOURCES, "ps-hid.cpp")]
    linked_dll = work / "dinput8.dll"
    subprocess.run([*flags, "-shared", "-s", "-Wl,--kill-at", "-DELP_PS_PROMPTS", "-DELP_PS_HID",
                    *inputs, "-lbcrypt", *libs, "-o", linked_dll], check=True,
                   env={**os.environ, "SOURCE_DATE_EPOCH": RELEASE_LOADER_EPOCH})
    if sha(linked_dll.read_bytes()) != RELEASE_LOADER_SHA:
        raise ValueError("The loader does not match the release. Use the toolchain in docs/BUILD.md.")
    linked_dll.rename(loader)
    return RELEASE_LOADER_SHA


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock_exe", type=Path, help="Unmodified Steam Bin32/bio4.exe.")
    parser.add_argument("--iscc", required=True, help="Path to Inno Setup 6.7.3 ISCC.exe.")
    parser.add_argument("--clang", default="i686-w64-mingw32-clang++")
    parser.add_argument("--verified-loader", type=Path, help="Use the validated release loader.")
    parser.add_argument("--cache", type=Path, default=ROOT / "dist/sdl-cache", help="Verified SDL archives")
    parser.add_argument("--test-controllers", action="store_true", help="Run the SDL virtual device tests")
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    args = parser.parse_args()

    stock = args.stock_exe.read_bytes()
    if sha(stock) != ORIGINAL_SHA:
        parser.error("The input executable does not match the supported Steam build.")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="elpestis-build-") as temp:
        work = Path(temp)
        build_engine(stock, work, args.clang)
        loader_sha = build_loader(args, work)
        print(f"Verified loader SHA-256: {loader_sha}", flush=True)
        # Inno Setup records the source files' modification times in the installer.
        for name in ("bio4.payload", "engine.restore", "elpestis.dll", "Elpestis-SDL3.dll", "Elpestis-SDL3-LICENSE.txt"):
            os.utime(work / name, (RELEASE_PAYLOAD_EPOCH, RELEASE_PAYLOAD_EPOCH))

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
                f"/DRuntimeSha={SDL_SHA}", f"/DLicenseSha={SDL_LICENSE_SHA}",
                str(script_dir / "Elpestis.iss"),
            ],
            check=True,
        )

    installer = output / (INSTALLER + ".exe")
    checksum = sha(installer.read_bytes())
    if checksum != RELEASE_INSTALLER_SHA:
        raise ValueError("The installer does not match the release. Use Inno Setup 6.7.3 from docs/BUILD.md.")
    (output / "SHA256SUMS.txt").write_text(f"{checksum}  {installer.name}\n", encoding="ascii")
    print(f"{checksum}  {installer}")


if __name__ == "__main__":
    main()
