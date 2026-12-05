"""Build and apply the native RE4 UHD Steam 1.1.0 clock and display patch."""
import argparse
from pathlib import Path
import struct

from pe import build as build_laa, checksum, install, sha

BASE = 0x400000
TEXT_VA = 0x401000
TEXT_RAW = 0x400
STUB_VA = 0x9392E5
STUB_END = 0x939330
DESKTOP_MODE_ENTRY = 0x93921D
DIRECT3D_CONTINUATION = DESKTOP_MODE_ENTRY + 5

def jump(source, target, short=False):
    length = 2 if short else 5
    return (b"\xeb" if short else b"\xe9") + struct.pack(
        "<b" if short else "<i", target - source - length)

def build(original, stub):
    data = build_laa(original)
    edits = []

    def change(address, expected, replacement, meaning):
        off = address - TEXT_VA + TEXT_RAW
        if len(expected) != len(replacement) or data[off:off+len(expected)] != expected:
            raise ValueError(f"Unexpected code at {address:#x}: {meaning}")
        data[off:off+len(expected)] = replacement
        edits.append((hex(address - BASE), expected.hex(" "), replacement.hex(" "), meaning))

    def branch(address, expected, target, meaning):
        before = bytes.fromhex(expected)
        change(address, before, jump(address, target, len(before) == 2), meaning)

    # These branches skip, rather than rewrite, the relocated import operands.
    change(0x654931, b"\x6a\x00", b"\x90\x90", "Remove startup affinity mask argument")
    branch(0x65493F, "ff 15", 0x65494C, "Skip startup affinity probe")
    branch(0x65495C, "56 ff", 0x65496C, "Skip startup affinity restore")
    branch(0x6549C3, "6a 00", 0x6549D9, "Skip frame affinity probe")
    branch(0x654A1E, "84 c0", 0x654A3A, "Capture elapsed QPC time immediately")
    branch(0x654A5F, "dd 85", 0x654AC0, "Skip the wait and nominal simulation step")
    change(0x654AC2, struct.pack("<I", 0xB11480), struct.pack("<I", 0xB2D330),
           "Clamp the measured step to the existing 100 ms constant")
    change(0x654AE0, b"\x56", b"\x90", "Remove the frame affinity restore argument")
    branch(0x654AE4, "ff 15", 0x654AED, "Skip frame affinity restore")

    code = stub + jump(STUB_VA + len(stub), DIRECT3D_CONTINUATION)
    if len(code) > STUB_END - STUB_VA:
        raise ValueError("Display selector exceeds verified executable padding")
    change(0x9391E5, b"\x24", b"\x28", "Reserve the preferred refresh rate in the mode lookup")
    branch(DESKTOP_MODE_ENTRY, "8b 07 8b 48 18", STUB_VA, "Read the Direct3D desktop mode")
    change(0x93924F, bytes.fromhex("83 f8 3c"), bytes.fromhex("3b 45 d8"),
           "Compare each mode with the preferred refresh rate")
    change(STUB_VA, b"\xcc" * len(code), code, "Select desktop refresh when the resolution matches")

    pe, = struct.unpack_from("<I", data, 0x3c)
    checksum_offset = pe + 24 + 64
    struct.pack_into("<I", data, checksum_offset, checksum(data)[1])
    stored, calculated = checksum(data)
    if stored != calculated:
        raise ValueError("Incorrect final PE checksum")
    return data, edits


def read_stub(obj):
    machine, count = struct.unpack_from("<HH", obj)
    if machine != 0x14C:
        raise ValueError("Expected an x86 COFF object")
    optional_size, = struct.unpack_from("<H", obj, 16)
    for index in range(count):
        section = 20 + optional_size + index * 40
        name = obj[section:section + 8].rstrip(bytes(1))
        if name != b".text":
            continue
        length, offset = struct.unpack_from("<II", obj, section + 16)
        relocations, = struct.unpack_from("<H", obj, section + 32)
        if relocations or not length or offset + length > len(obj):
            raise ValueError("Invalid or relocatable clock/display stub")
        return obj[offset:offset + length]
    raise ValueError("Missing COFF code section")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-laa", "restore-original"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    original = (root / "bio4.steam-original.exe").read_bytes()
    laa = build_laa(original)
    desired, edits = build(original, read_stub((root / "display-refresh.obj").read_bytes()))
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(desired)
    elif args.action == "apply":
        install(args.exe, laa, desired)
    elif args.action == "restore-laa":
        install(args.exe, desired, laa)
    elif args.action == "restore-original":
        before = args.exe.read_bytes()
        if before not in (original, laa, desired):
            raise ValueError("Unexpected installed build")
        install(args.exe, before, original)
    installed = args.exe.read_bytes()
    if installed not in (original, laa, desired):
        raise ValueError("Unrecognized image")
    print("Variant:", "native" if installed == desired else "LAA" if installed == laa else "Steam")
    print("SHA-256:", sha(installed))
    for rva, before, after, meaning in edits:
        print(rva, before, "->", after, meaning)

if __name__ == "__main__":
    main()
