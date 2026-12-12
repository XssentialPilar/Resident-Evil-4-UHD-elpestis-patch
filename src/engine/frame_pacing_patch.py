
"""Apply the validated irregular-frame clock on top of the native RE4 v3."""
import argparse
from pathlib import Path
import struct

from pe import checksum, install, sha
from display_patch import TEXT_RAW, TEXT_VA, jump, read_stub
from timing_patch import make as make_v3, omit_relocated_operands

V3_HASH = "10d1edcf448f446f65b35f4608cb4f4852b3afcb813058ea15f578cf0adab197"
CAVE = 0x749600
CAVE_LIMIT = 0x749920
FRAME_TABLE = struct.Struct("<6I")
STATE_RVA = 0x137D000
V3_STATE_SIZE = 0x8000
CLOCK_PAGE_SIZE = 0x1000


def make(root):
    _, _, baseline = make_v3(root)
    if sha(baseline) != V3_HASH:
        raise ValueError("Expected the verified native RE4 v3")
    image = bytearray(baseline)
    code = read_stub((root / "frame-time.obj").read_bytes())
    if len(code) < FRAME_TABLE.size or CAVE + len(code) > CAVE_LIMIT:
        raise ValueError("Frame clock stub is outside its audited region")
    entries = FRAME_TABLE.unpack_from(code)
    if not all(FRAME_TABLE.size <= entry < len(code) for entry in entries):
        raise ValueError("Invalid frame clock entry offsets")
    frame_entry, repeat_entry, timeout_entry, gravity_entry, drop_entry, _ = (
        CAVE + relative for relative in entries
    )

    def write(address, old, new):
        i = address - TEXT_VA + TEXT_RAW
        if len(old) != len(new) or image[i:i + len(old)] != old:
            raise ValueError(f"Unexpected executable bytes at {address:#x}")
        image[i:i + len(old)] = new

    def redirect(address, expected, destination, opcode):
        old = bytes.fromhex(expected)
        instruction = bytes([opcode]) + jump(address, destination)[1:]
        write(address, old, instruction.ljust(len(old), b"\x90"))

    write(CAVE, len(code) * b"\xcc", code)
    # Leave the old clamp and its HIGHLOW relocation in place. Branch
    # straight from the existing pacing stub after it accepts the frame.
    redirect(0x746BA7, "e9 14 df f0 ff", frame_entry, 0xE9)
    # The original first-press code is untouched and still signals immediately.
    # These known call sites only consume hold-repeat delays.
    for address, expected in (
        (0x96A1C8, "e8 17 8a a9 ff"),
        (0x96A1D0, "e8 0f 8a a9 ff"),
        (0x96A630, "e8 af 85 a9 ff"),
        (0x96A641, "e8 9e 85 a9 ff"),
    ):
        redirect(address, expected, repeat_entry, 0xE8)
    redirect(0x745D39, "d8 60 70 d9 9e 78 01 00 00", timeout_entry, 0xE8)


    redirect(0x5CE84C, "dc 25 40 f8 b0 00", gravity_entry, 0xE8)
    redirect(0x5CE889, "e8 d5 96 e3 ff", drop_entry, 0xE8)

    # Only the already-open branch (6C02C7..6C06FA) places the box directly
    # into its final state. The opening animation uses the live step as before.
    for register, addresses in (
        (0x40, (0x6C0300, 0x6C0369, 0x6C03DD, 0x6C0445, 0x6C04C2,
                0x6C0549, 0x6C05BD, 0x6C0630)),
        (0x41, (0x6C0323, 0x6C0390, 0x6C0404, 0x6C0461, 0x6C04EE,
                0x6C0570, 0x6C05E6, 0x6C064B, 0x6C06B9)),
        (0x42, (0x6C02E1, 0x6C0343, 0x6C03B7, 0x6C0420, 0x6C048D,
                0x6C0524, 0x6C0597, 0x6C0673, 0x6C06D0)),
    ):
        for address in addresses:
            write(address, bytes([0xD9, register, 0x70]), b"\xd9\xe8\x90")
    write(0x6C0605, b"\xd8\x4a\x70", b"\x90" * 3)
    write(0x6C068D, b"\xd8\x48\x70", b"\x90" * 3)

    pe, = struct.unpack_from('<I', image, 0x3C)
    optional = pe + 24
    count, = struct.unpack_from("<H", image, pe + 6)
    opt_len, = struct.unpack_from("<H", image, pe + 20)
    section = optional + opt_len + (count - 1) * 40
    name, size, rva, raw_size, raw = struct.unpack_from("<8sIIII", image, section)
    if (name, size, rva, raw_size, raw) != (b".re4time", V3_STATE_SIZE, STATE_RVA, 0, 0):
        raise ValueError("Unexpected private state area")
    omit_relocated_operands(image, section - 40, optional + 96 + 5 * 8, (0x5CE84E,))
    new_size = size + CLOCK_PAGE_SIZE
    struct.pack_into("<I", image, section + 8, new_size)
    struct.pack_into("<I", image, optional + 56, STATE_RVA + new_size)
    bss, = struct.unpack_from("<I", image, optional + 12)
    struct.pack_into("<I", image, optional + 12, bss + CLOCK_PAGE_SIZE)
    struct.pack_into("<I", image, optional + 64, checksum(image)[1])
    stored, computed = checksum(image)
    if stored != computed:
        raise ValueError("Frame clock checksum validation failed")
    return baseline, image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-v3"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    baseline, image = make(Path(__file__).resolve().parent)
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(image)
    elif args.action == "apply":
        install(args.exe, baseline, image)
    elif args.action == "restore-v3":
        install(args.exe, image, baseline)
    actual = args.exe.read_bytes()
    if actual not in (baseline, image):
        raise ValueError("Unexpected installed build")
    print("Version:", "v4" if actual == image else "v3", "SHA-256:", sha(actual))


if __name__ == "__main__":
    main()
