"""Assemble the geometry-driven audio revision over the audited Steam image."""

import argparse
from pathlib import Path
import re
import struct

from aspect_patch import make as make_v16
from pe import checksum, install, sha
from display_patch import BASE, TEXT_RAW, TEXT_VA, jump, read_stub


V16 = "700418da4ab5be408a8a34f7cbf62aed4a8024bba3c2940e2986bc3070d084fc"
V17 = "75b5073995dea82292dfc3beb7ef8c2b7a54eee25ad2ab7fef857f34cffa7ab8"
V18 = "d3a27c57738bb2081918ae7178c78238caa6ca0154297469e93b7e734c4b9a69"
V19 = "572e52117a55374b691d346f7524861df5505347f289ad6554ec548cee83c782"
V20 = "57d4238902cc985d81e09f4a7007904cc38f4efde48d91d7618f9d160e77ff55"
V21 = "a7c4d729b84d57ccca7f62abb0516ced93910fbb023a703d76d0035c0016bedd"
V22 = "07a37143fdffd62c8ce5a009082267f995edb86589fef58b56bc02da0f938e6a"
PREVIOUS = {
    V17: "bio4.native-v17-recintos.exe",
    V18: "bio4.native-v18-propagacion.exe",
    V19: "bio4.native-v19-aberturas.exe",
    V20: "bio4.native-v20-propagacion.exe",
    V21: "bio4.native-v21-final.exe",
    V22: "bio4.native-v22-aberturas-y-pasos.exe",
}
ADAPTER = 0xAC6000
MODEL = 0xAC6600
STATE, STATE_BYTES = 0x1386700, 2296
MOTION_STATE, MOTION_BYTES = 0x1387000, 0x1000
MODEL_ENTRIES = (b"_re4path", b"_re4room", b"_re4verb", b"_re4rge",
                 b"_re4atm", b"_re4play", b"_re4dup", b"_re4evt", b"_re4fot")

MOTION_WINDOW = re.compile(
    rb"\xd9\x05.{4}\xd8(?P<actor>[\x9e\x9f])\x90\x02\x00\x00"
    rb"(?:\x83\xc4\x08)?\xdf\xe0\xf6\xc4\x05\x7a(?P<skip>.)"
    rb"\xd9\x05.{4}\xd8(?P=actor)\x90\x02\x00\x00"
    rb"\xdf\xe0\xf6\xc4\x41\x75(?P<end>.)",
    re.DOTALL,
)


def motion_cue_calls(image):
    offset_to_va = TEXT_VA - TEXT_RAW
    for window in MOTION_WINDOW.finditer(image):
        end = window.end() + int.from_bytes(window["end"], "little", signed=True)
        if end != window.end("skip") + int.from_bytes(window["skip"], "little", signed=True):
            continue
        for offset in range(window.end(), end - 4):
            if image[offset] != 0xE8:
                continue
            address = offset_to_va + offset
            displacement, = struct.unpack_from("<i", image, offset + 1)
            # These two call sites advance ESI from the actor to its position.
            if address + 5 + displacement == 0x40ADC1 and address not in (0x4833D5, 0x7342AA):
                yield address, image[offset:offset + 5], 12 if window["actor"] == b"\x9e" else 13


def model_bytes(obj):
    machine, count, _, symbols, symbol_count, optional, _ = struct.unpack_from("<HHIIIHH", obj)
    if machine != 0x14C or optional:
        raise ValueError("The acoustics model must be a native x86 COFF object")
    sections = {}
    for index in range(count):
        header = 20 + 40 * index
        name = obj[header:header + 8].rstrip(b"\0")
        size, offset, reloc = struct.unpack_from("<III", obj, header + 16)
        fixes, = struct.unpack_from("<H", obj, header + 32)
        sections[name] = (index + 1, obj[offset:offset + size], reloc, fixes)
    text_id, instructions, reloc, fixes = sections[b".text"]
    read_id, literals, _, read_fixes = sections[b".rdata"]
    if read_fixes:
        raise ValueError("Unexpected relocation in the model constants")
    entries = {}
    index = 0
    while index < symbol_count:
        name, offset, section, _, _, aux = struct.unpack_from("<8sIhHBB", obj, symbols + index * 18)
        if section == text_id:
            entries[name.rstrip(b"\0")] = offset
        index += 1 + aux
    table_size = len(MODEL_ENTRIES) * 4
    layout = struct.pack(f"<{len(MODEL_ENTRIES)}I", *(table_size + entries[name] for name in MODEL_ENTRIES))
    data = bytearray(layout + instructions)
    data.extend(b"\xcc" * (-len(data) % 16))
    constants = len(data)
    data.extend(literals)
    new_reloc = []
    for index in range(fixes):
        offset, symbol, kind = struct.unpack_from("<IIH", obj, reloc + index * 10)
        value, section = struct.unpack_from("<Ih", obj, symbols + symbol * 18 + 8)
        addend, = struct.unpack_from("<I", instructions, offset)
        if kind == 0x14 and section == text_id:
            relative = (addend + value - offset - 4) & 0xFFFFFFFF
            struct.pack_into("<I", data, offset + table_size, relative)
        elif kind == 6 and section == read_id and 0 <= value + addend < len(literals):
            struct.pack_into("<I", data, offset + table_size, MODEL + constants + value + addend)
            new_reloc.append(MODEL - BASE + offset + table_size)
        else:
            raise ValueError(f"Unsupported acoustics relocation {kind:#x} at {offset:#x}")
    return data, new_reloc


def extend_relocations(image, header, directory, addresses):
    virtual_size, rva, capacity, raw = struct.unpack_from("<IIII", image, header + 8)
    start, size = struct.unpack_from("<II", image, directory)
    if image[header:header + 8] != b".reloc\0\0" or start != rva or size > min(capacity, virtual_size):
        raise ValueError("Unexpected base relocation table")
    pages = {}
    cursor = raw
    while cursor < raw + size:
        page, length = struct.unpack_from("<II", image, cursor)
        if length < 8 or length % 2 or cursor + length > raw + size or page in pages:
            raise ValueError("Invalid relocation block")
        pages[page] = list(struct.unpack_from(f"<{(length - 8) // 2}H", image, cursor + 8))
        cursor += length
    for address in addresses:
        page, offset = address & ~0xFFF, address & 0xFFF
        fixes = pages.setdefault(page, [])
        if (0x3000 | offset) in fixes:
            raise ValueError("Duplicate acoustics relocation")
        fixes.append(0x3000 | offset)
    new = bytearray()
    for page, fixes in sorted(pages.items()):
        if len(fixes) % 2:
            fixes.append(0)
        new += struct.pack(f"<II{len(fixes)}H", page, 8 + len(fixes) * 2, *fixes)
    if len(new) > min(capacity, virtual_size):
        raise ValueError("Insufficient base relocation padding")
    if any(image[raw + size:raw + len(new)]):
        raise ValueError("Base relocation expansion would overwrite data")
    image[raw:raw + len(new)] = new
    struct.pack_into("<I", image, directory + 4, len(new))


def make(root):
    _, baseline = make_v16(root)
    if sha(baseline) != V16:
        raise ValueError("Expected the verified cinematic and HUD revision")
    image = bytearray(baseline)
    adapter = read_stub((root / "acoustics-native.obj").read_bytes())
    model, reloc = model_bytes((root / "acoustics-model.obj").read_bytes())
    entries = struct.unpack_from("<15I", adapter)
    if any(not 60 <= entry < len(adapter) for entry in entries) or len(adapter) > MODEL - ADAPTER:
        raise ValueError("Invalid acoustic adapter offsets")
    if MODEL + len(model) > 0xACB000:
        raise ValueError("Acoustic code exceeds the verified executable region")

    def replace(address, expected, updated):
        off = address - TEXT_VA + TEXT_RAW
        if len(expected) != len(updated) or image[off:off + len(expected)] != expected:
            raise ValueError(f"Unexpected bytes at {address:#x}")
        image[off:off + len(expected)] = updated

    replace(ADAPTER, b"\xcc" * len(adapter), adapter)
    replace(MODEL, b"\xcc" * len(model), model)
    for address, expected, opcode, target in (
        (0x94FDCD, "b8 00 00 e1 43", 0xE9, 0),
        (0x96CB46, "e8 f1 80 a9 ff", 0xE8, 1),
        (0x69A320, "68 00 08 00 00", 0xE9, 2),
        (0x69A379, "8b 54 24 08 8b 47 10", 0xE9, 3),
        (0x69A3C3, "8d 93 6c a8 29 00 6a 00 6a 0c", 0xE9, 4),
        (0x69A620, "53 56 57 e8 00 00 00 00", 0xE9, 5),
        (0x96E4B4, "e8 53 e5 07 00", 0xE8, 6),
        (0x96E4C8, "e8 3f e5 07 00", 0xE8, 6),
        (0x9707F7, "e8 10 c2 07 00", 0xE8, 6),
        (0x97081C, "e8 eb c1 07 00", 0xE8, 6),
        (0x69A5A0, "8d 83 78 a8 29 00", 0xE8, 7),
        (0x97B829, "e8 c1 e0 a8 ff", 0xE8, 8),
        (0x9776EE, "8b 03 5b 33 cd", 0xE9, 9),
        (0x977E1D, "e8 ea 9e a8 ff", 0xE8, 10),
        (0x97D4E0, "55 8b ec 51 53 56", 0xE9, 11),
        (0x96E2C9, "8b 45 10 8d 7d 0c", 0xE9, 14),
    ):
        before = bytes.fromhex(expected)
        ins = bytes([opcode]) + jump(address, ADAPTER + entries[target])[1:]
        replace(address, before, ins.ljust(len(before), b"\x90"))
    for address in (0x69A38F, 0x69A3AE, 0x69A5A8):
        replace(address, b"\x01", b"\x02")
    for address in (0x977657, 0x977DDF):
        replace(address, b"\x10", b"\x0c")
    animated_sounds = list(motion_cue_calls(baseline[:TEXT_RAW + 0x706200]))
    for address, before, target in animated_sounds:
        replace(address, before, b"\xe8" + jump(address, ADAPTER + entries[target])[1:])
    if not {0x906773, 0x9067B8, 0x906853, 0x906898} <= {address for address, _, _ in animated_sounds}:
        raise ValueError("Expected the verified left and right footstep markers")
    pe, = struct.unpack_from("<I", image, 0x3C)
    optional = pe + 24
    sections, = struct.unpack_from("<H", image, pe + 6)
    length, = struct.unpack_from("<H", image, pe + 20)
    state = optional + length + (sections - 1) * 40
    size, rva = struct.unpack_from("<II", image, state + 8)
    if image[state:state + 8] != b".re4time" or not rva <= STATE < STATE + STATE_BYTES <= rva + size:
        raise ValueError("Acoustic cache exceeds the reserved state section")
    if rva + size != MOTION_STATE or struct.unpack_from("<I", image, optional + 56)[0] != MOTION_STATE:
        raise ValueError("Unexpected motion-audio reservation boundary")
    struct.pack_into("<I", image, state + 8, size + MOTION_BYTES)
    struct.pack_into("<I", image, optional + 56, MOTION_STATE + MOTION_BYTES)
    bss_size, = struct.unpack_from("<I", image, optional + 12)
    struct.pack_into("<I", image, optional + 12, bss_size + MOTION_BYTES)
    extend_relocations(image, state - 40, optional + 96 + 5 * 8, reloc)
    struct.pack_into("<I", image, optional + 64, checksum(image)[1])
    if len(set(checksum(image))) != 1:
        raise ValueError("Invalid acoustic revision checksum")
    return baseline, image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-v16", "restore-v17", "restore-v18",
                                           "restore-v19", "restore-v20", "restore-v21", "restore-v22"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    baseline, image = make(root)
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(image)
    elif args.action == "apply":
        current = args.exe.read_bytes()
        install(args.exe, current if sha(current) in PREVIOUS else baseline, image)
    elif args.action == "restore-v16":
        current = args.exe.read_bytes()
        install(args.exe, current if sha(current) in PREVIOUS else image, baseline)
    elif args.action.startswith("restore-v"):
        expected = {"restore-v17": V17, "restore-v18": V18, "restore-v19": V19,
                    "restore-v20": V20, "restore-v21": V21, "restore-v22": V22}[args.action]
        prior = (root / PREVIOUS[expected]).read_bytes()
        if sha(prior) != expected:
            raise ValueError("Expected a verified acoustics backup")
        current = args.exe.read_bytes()
        install(args.exe, current if sha(current) in PREVIOUS else image, prior)
    actual = args.exe.read_bytes()
    digest = sha(actual)
    if actual not in (baseline, image) and digest not in PREVIOUS:
        raise ValueError("Unrecognized executable")
    version = "v23 spatial acoustics" if actual == image else {
        V17: "v17", V18: "v18", V19: "v19", V20: "v20", V21: "v21", V22: "v22",
    }.get(digest, "v16")
    print("Version:", version, "SHA-256:", digest)


if __name__ == "__main__":
    main()
