"""Build the native arbitrary-aspect revision of the audited Steam executable."""
import argparse
from pathlib import Path
import struct

from audio_patch import make as make_v15
from pe import checksum, install, sha
from display_patch import TEXT_RAW, TEXT_VA, jump, read_stub
from timing_patch import omit_relocated_operands

V15_HASH = "de374f91e848c940b80d9f8e695ed55425aa96e3438035a928414e6329628b13"
PREVIEW_HASH = "1f744d3b4e744ea4463ed5b51d5ccebf1f689509147391f3b07015ff593b5f04"
FRAMING_PREVIEW_HASH = "6d0f07fc8e36da76258f5d77a9b8c4498dc108b2a7c5dedcca78baa0d0746ec6"
GAMEPLAY_HASH = "4a05a0353c686fbe7008da2c7628b7fcc4910f95ada6e9a93f15ecf66553aaa6"
BACKDROP_PREVIEW_HASH = "3e3d03c489142940d5892c779f44df58d0ef3d2b5ce18db58b24b646bffaabe8"
SCREENS_HASH = "94edfe19a114597c5f1c647b2cd736fc58a5da982489d1d8315709c8034a1a87"
HUD_HASH = "1cceb25c0feca9bad173b13272037d6069db304ecad688039503bbddc1de7c34"
INTERIM_HASHES = (PREVIEW_HASH, FRAMING_PREVIEW_HASH, GAMEPLAY_HASH, BACKDROP_PREVIEW_HASH, SCREENS_HASH, HUD_HASH)
CAVE, MODEL, LIMIT = 0x6A4960, 0x6A4D00, 0x6A5610
STATE, STATE_SIZE = 0x1386600, 96
CAMERA_READS = (
    0x59F4FC, 0x59F542, 0x59F568, 0x5EC33F, 0x5EC369, 0x5F4AAE, 0x5F935B, 0x605276,
    0x606552, 0x60E844, 0x613BC5, 0x62C099, 0x643E61, 0x6446BD, 0x65B201, 0x6D423E,
    0x6DEA23, 0x6E8B13, 0x6EFEDD, 0x6EFF6B, 0x6EFFDD, 0x6F0053, 0x77257D, 0x79AC29,
)
UI_WIDTH_READS = (0x6A64BD, 0x6A70D2, 0x6A8D8D, 0x6DDA7F, 0x6DF4B2)


def read_model(obj):
    code = read_stub(obj)
    start, count = struct.unpack_from("<II", obj, 8)
    if not start or start + count * 18 > len(obj):
        raise ValueError("Invalid aspect-ratio COFF symbol table")
    entries = {}
    names = (b"_re4as", b"_re4fit", b"_re4bg")
    index = 0
    while index < count:
        name, offset, section, _, _, aux = struct.unpack_from("<8sIhHBB", obj, start + index * 18)
        if name.rstrip(b"\0") in names:
            if section != 1 or offset >= len(code):
                raise ValueError("Aspect-ratio routine is outside the verified text section")
            entries[name.rstrip(b"\0")] = offset
        index += 1 + aux
    if entries.keys() != set(names):
        raise ValueError("Missing C++ aspect-ratio entry")
    header_size = len(names) * 4
    return struct.pack("<3I", *(entries[name] + header_size for name in names)) + code


def make(root):
    _, original = make_v15(root)
    if sha(original) != V15_HASH:
        raise ValueError("Expected the verified Steam v15 executable")
    image = bytearray(original)
    code = read_stub((root / "aspect-native.obj").read_bytes())
    table_size = 16 * 4
    if not table_size < len(code) <= MODEL - CAVE:
        raise ValueError("Aspect-ratio code exceeds the verified executable padding")
    offsets = struct.unpack_from("<16I", code)
    if any(not table_size <= offset < len(code) for offset in offsets):
        raise ValueError("Invalid aspect-ratio entry table")
    (setup, camera, world_mul, world_div, ui_div, effect, ui, media, background, focal,
     frustum, refresh, hud, overlay, backdrop, action_label_y) = (CAVE + offset for offset in offsets)

    def replace(address, old, new):
        offset = address - TEXT_VA + TEXT_RAW
        if len(old) != len(new) or image[offset:offset + len(old)] != old:
            raise ValueError(f"Unexpected executable bytes at {address:#x}")
        image[offset:offset + len(old)] = new

    def call(address, before, target):
        old = bytes.fromhex(before)
        instruction = b"\xe8" + jump(address, target)[1:]
        replace(address, old, instruction.ljust(len(old), b"\x90"))

    replace(CAVE, b"\xcc" * len(code), code)
    model = read_model((root / "aspect-model.obj").read_bytes())
    if len(model) > LIMIT - MODEL:
        raise ValueError("C++ aspect-ratio routines exceed the verified executable padding")
    replace(MODEL, b"\xcc" * len(model), model)
    # Display text follows SYSTEM_SAVE_WORK::language, which can differ
    # from the language-family flag saved with a campaign.
    replace(0x96A8D1, bytes.fromhex("8b 82 3c 6f 80 00"), bytes.fromhex("8b 82 40 6f 80 00"))
    replace(0x96A8DB, bytes.fromhex("0f b6 80 a3 4f 00 00"), bytes.fromhex("0f b6 40 08 90 90 90"))
    call(0x93A3AF, "a3 2c d7 0e 01 89 0d 28 d7 0e 01", setup)
    relocated = [0x93A3B0, 0x93A3B6]
    for addresses, before, target in (
        (CAMERA_READS, "d9 05 7c 37 b1 00", camera),
        (UI_WIDTH_READS, "dc 35 78 06 b2 00", ui_div),
        ((0x9409FA,), "dc 0d 78 06 b2 00", world_mul),
        ((0x9769B3,), "dc 35 78 06 b2 00", world_div),
        ((0x5F9341,), "dc 0d 88 80 b1 00", effect),
    ):
        for address in addresses:
            call(address, before, target)
            relocated.append(address + 2)
    for address, before, target in (
        (0x6A6192, "e8 1a 61 d6 ff", ui),
        (0x7179E2, "e8 ca 48 cf ff", ui),
        (0x717F49, "e8 63 43 cf ff", ui),
        (0x9E4CC7, "e8 e5 75 a2 ff", ui),
        (0x657099, "e8 13 52 db ff", media),
        (0x6CCE03, "e8 a9 f4 d3 ff", media),
        (0x640C13, "f6 82 20 50 00 00 40", background),
        (0x973494, "d9 5d 0c d9 45 0c", focal),
        (0x973560, "d9 5d 0c d9 45 0c", focal),
        (0x6EF213, "8d 7b 48 8d 43 54", frustum),
        (0x6EFF4E, "da e9 df e0 f6 c4 44", refresh),
        (0x642E52, "e8 3e b5 dc ff", hud),
        (0x64A288, "e8 ec b2 db ff", overlay),
        (0x58A167, "d9 86 98 00 00 00", action_label_y),
        (0x58A1D8, "d9 86 98 00 00 00", action_label_y),
    ):
        call(address, before, target)
    replace(0x40810C, jump(0x40810C, 0x644F10), jump(0x40810C, backdrop))

    pe, = struct.unpack_from("<I", image, 0x3C)
    optional = pe + 24
    count, = struct.unpack_from("<H", image, pe + 6)
    opt_length, = struct.unpack_from("<H", image, pe + 20)
    section = optional + opt_length + (count - 1) * 40
    name, size, rva, raw, _, _, _, _, _, flags = struct.unpack_from("<8s6I2HI", image, section)
    if name != b".re4time" or raw or flags != 0xC0000080 or not rva <= STATE < STATE + STATE_SIZE <= rva + size:
        raise ValueError("Aspect state is outside the verified writable PE section")
    omit_relocated_operands(image, section - 40, optional + 96 + 5 * 8, relocated)
    struct.pack_into("<I", image, optional + 64, checksum(image)[1])
    stored, calculated = checksum(image)
    if stored != calculated:
        raise ValueError("Aspect ratio revision failed the PE checksum check")
    return bytes(original), image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-v15"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    original, revised = make(Path(__file__).resolve().parent)
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(revised)
    elif args.action == "apply":
        current = args.exe.read_bytes()
        install(args.exe, current if sha(current) in INTERIM_HASHES else original, revised)
    elif args.action == "restore-v15":
        current = args.exe.read_bytes()
        install(args.exe, current if sha(current) in INTERIM_HASHES else revised, original)
    actual = args.exe.read_bytes()
    if actual not in (original, revised):
        raise ValueError("Unexpected installed executable")
    print("Version:", "v16 adaptive aspect ratio" if actual == revised else "v15", "SHA-256:", sha(actual))


if __name__ == "__main__":
    main()
