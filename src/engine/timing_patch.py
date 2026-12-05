
"""Install or revert the verified RE4 UHD motion and play-time changes."""
import argparse
from pathlib import Path
import struct

from pe import checksum, install, sha
from video_menu_patch import make as make_v2
from display_patch import BASE, TEXT_VA, TEXT_RAW, jump, read_stub

CAVE = 0x746BD0
CAVE_LIMIT = 0x746E00
STATE_RVA = 0x137D000
STATE_SIZE = 0x8000
V2_HASH = "5a72008ed25ed3d8e7555298b758d87453e89443dc0f94d968cea1080303e751"


def omit_relocated_operands(image, section, directory, addresses):
    virtual_size, rva, raw_size, raw = struct.unpack_from("<IIII", image, section + 8)
    directory_rva, size = struct.unpack_from("<II", image, directory)
    if (directory_rva != rva or not size or size > min(virtual_size, raw_size)
            or image[section:section + 8] != b".reloc\0\0"):
        raise ValueError("Unrecognized relocation directory")
    pending = {address - BASE for address in addresses}
    block = raw
    end = raw + size
    while block < end:
        page, length = struct.unpack_from("<II", image, block)
        if length < 8 or length % 2 or block + length > end:
            raise ValueError("Invalid relocation block")
        for offset in range(block + 8, block + length, 2):
            value, = struct.unpack_from("<H", image, offset)
            address = page + (value & 0xFFF)
            if value >> 12 == 3 and address in pending:
                # The original absolute operand is now a relative CALL.
                struct.pack_into("<H", image, offset, 0)
                pending.remove(address)
        block += length
    if pending:
        raise ValueError(f"Missing relocations for {sorted(pending)}")


def make(root):
    original, _, v2 = make_v2(root)
    if sha(v2) != V2_HASH:
        raise ValueError("Expected the verified second revision")
    revised = bytearray(v2)
    code = read_stub((root / "motion-time.obj").read_bytes())
    if CAVE + len(code) > CAVE_LIMIT:
        raise ValueError("Motion code does not fit executable padding")
    entries = [CAVE + offset for offset in struct.unpack_from("<5I", code)]

    def write(address, before, after):
        index = address - TEXT_VA + TEXT_RAW
        if len(before) != len(after) or revised[index:index + len(before)] != before:
            raise ValueError(f"Unexpected bytes at virtual address {address:#x}")
        revised[index:index + len(before)] = after

    def redirect(address, expected, target, opcode=0xE9):
        before = bytes.fromhex(expected)
        instruction = bytes([opcode]) + jump(address, target)[1:]
        write(address, before, instruction.ljust(len(before), b"\x90"))

    write(CAVE, b"\xcc" * len(code), code)
    redirect(0x661704, "88 86 c4 00 00 00 88 86 c5 00 00 00", entries[0])
    redirect(
        0x65F32C,
        "fe 8a c5 00 00 00 0f b6 82 c4 00 00 00 0f b6 8a c5 00 00 00 "
        "89 85 20 ff ff ff 2b c1 89 85 24 ff ff ff 8b b7 f4 00 00 00 "
        "db 85 24 ff ff ff da b5 20 ff ff ff d9 9d 1c ff ff ff",
        entries[1],
    )
    redirect(
        0x662889,
        "0f b6 8e c5 00 00 00 8d 41 ff 85 c0 7e 49 0f b6 86 c4 00 00 00 "
        "89 45 ac 2b c1 40 89 45 b0 db 45 b0 da 75 ac d9 5d b0",
        entries[2],
    )
    left_turns = (0x7636D9, 0x766069, 0x7660B6, 0x766167, 0x7661B4)
    right_turns = (0x7636FA, 0x76607B, 0x7660A4, 0x766179, 0x7661A2)
    for address in left_turns:
        redirect(address, "d8 25 ec 66 c6 00", entries[3], 0xE8)
    for address in right_turns:
        redirect(address, "d8 05 ec 66 c6 00", entries[4], 0xE8)

    # Reuse the first clock sample as the next reference. Reading twice can
    # discard a second when the timer crosses its integer boundary in between.
    before = bytes.fromhex(
        "2b 41 5c 01 86 a4 4f 00 00 e8 84 11 db ff 8b 15 3c 6f c0 00 89 42 5c"
    )
    after = bytes.fromhex("89 c2 2b 41 5c 01 86 a4 4f 00 00 89 51 5c")
    # The skipped MOV still has a PE relocation on its absolute operand.
    # Keep its bytes and relocation intact by jumping past it.
    write(0x656DC2, before, after + b"\xeb\x07" + before[16:])
    # The jump covers the rest of the old sequence up to 0x656DD9.

    pe, = struct.unpack_from("<I", revised, 0x3C)
    optional = pe + 24
    count, = struct.unpack_from("<H", revised, pe + 6)
    opt_len, = struct.unpack_from("<H", revised, pe + 20)
    section = optional + opt_len + count * 40
    headers, = struct.unpack_from("<I", revised, optional + 60)
    image_size, = struct.unpack_from("<I", revised, optional + 56)
    if section + 40 > headers or any(revised[section:section + 40]) or image_size != STATE_RVA:
        raise ValueError("Unrecognized space for the motion state section")
    omit_relocated_operands(
        revised, section - 40, optional + 96 + 5 * 8,
        (address + 2 for address in left_turns + right_turns),
    )
    struct.pack_into("<H", revised, pe + 6, count + 1)
    struct.pack_into(
        "<8sIIIIIIHHI", revised, section,
        b".re4time", STATE_SIZE, STATE_RVA, 0, 0, 0, 0, 0, 0, 0xC0000080,
    )
    struct.pack_into("<I", revised, optional + 56, STATE_RVA + STATE_SIZE)
    bss, = struct.unpack_from("<I", revised, optional + 12)
    struct.pack_into("<I", revised, optional + 12, bss + STATE_SIZE)
    check = optional + 64
    struct.pack_into("<I", revised, check, checksum(revised)[1])
    stored, calculated = checksum(revised)
    if stored != calculated:
        raise ValueError("Revised PE checksum mismatch")
    return original, v2, revised


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-v2"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    _, v2, revised = make(Path(__file__).resolve().parent)
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(revised)
    elif args.action == "apply":
        install(args.exe, v2, revised)
    elif args.action == "restore-v2":
        install(args.exe, revised, v2)
    current = args.exe.read_bytes()
    if current not in (v2, revised):
        raise ValueError("Unrecognized installed version")
    print("Version:", "v3" if current == revised else "v2", "SHA-256:", sha(current))


if __name__ == "__main__":
    main()
