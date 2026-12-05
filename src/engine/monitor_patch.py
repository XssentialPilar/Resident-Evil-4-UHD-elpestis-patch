
"""Apply the verified native RE4 monitor and Direct3D allocation changes."""
import argparse
from pathlib import Path
import struct

from frame_pacing_patch import make as make_v4
from pe import checksum, install, sha
from display_patch import TEXT_RAW, TEXT_VA, jump, read_stub

V4_HASH = "42a1f75222c3596cf4b3918d6c68d529f3ec149f22cb8c5afe4a644ec21309ae"
CAVE = 0x96A8A0
LIMIT = 0x96B300


def make(root):
    _, baseline = make_v4(root)
    if sha(baseline) != V4_HASH:
        raise ValueError("Expected the verified native RE4 v4")
    image = bytearray(baseline)
    code = read_stub((root / "display-mode.obj").read_bytes())
    if len(code) < 20 or CAVE + len(code) > LIMIT:
        raise ValueError("Display code exceeds the audited executable region")
    label, desktop, rank, vertex, index = (
        CAVE + offset for offset in struct.unpack_from("<5I", code)
    )

    def write(address, old, new):
        offset = address - TEXT_VA + TEXT_RAW
        if len(old) != len(new) or image[offset:offset + len(old)] != old:
            raise ValueError(f"Unexpected instructions at {address:#x}")
        image[offset:offset + len(old)] = new

    def redirect(address, expected, target, opcode=0xE9):
        old = bytes.fromhex(expected)
        relative = bytes([opcode]) + jump(address, target)[1:]
        write(address, old, relative.ljust(len(old), b"\x90"))

    write(CAVE, len(code) * b"\xcc", code)
    redirect(0x7450B2, "e9 96 1a 00 00", label)
    redirect(0x93921D, "e9 c3 00 00 00", desktop)
    redirect(0x93924C, "8b 45 f4 3b 45 d8", rank)
    for push_length in (0x939DF7, 0x939E21, 0x939E4B, 0x939E75,
                        0x94BC10, 0x94BE2E, 0x94BE5B, 0x94BE88):
        redirect(push_length + 6, "8b 41 68 ff d0", vertex, 0xE8)
    for push_length in (0x939EA0, 0x94BEB2):
        redirect(push_length + 6, "8b 41 6c ff d0", index, 0xE8)

    pe, = struct.unpack_from("<I", image, 0x3C)
    struct.pack_into("<I", image, pe + 24 + 64, checksum(image)[1])
    stored, calculated = checksum(image)
    if stored != calculated:
        raise ValueError("Display revision did not pass PE checksum validation")
    return baseline, image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-v4"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    baseline, image = make(Path(__file__).resolve().parent)
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(image)
    elif args.action == "apply":
        install(args.exe, baseline, image)
    elif args.action == "restore-v4":
        install(args.exe, image, baseline)
    actual = args.exe.read_bytes()
    if actual not in (baseline, image):
        raise ValueError("Unexpected installed build")
    print("Version:", "v5" if actual == image else "v4", "SHA-256:", sha(actual))


if __name__ == "__main__":
    main()
