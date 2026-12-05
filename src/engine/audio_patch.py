"""Build and install RE4 UHD's native positional audio revision."""
import argparse
from pathlib import Path
import struct

from pe import checksum, install, sha
from monitor_patch import make as make_v5
from display_patch import TEXT_RAW, TEXT_VA, jump, read_stub
from timing_patch import omit_relocated_operands

V5_HASH = "9eae6251613ba738ffb55adbd3fd740d54ac290628053243bc3bbf6b6f80fd2e"
PREVIEW_HASH = "d3caf9f100f19abf63407ce39b040f91b10c3db206a25a91219467ee868acc54"
V6_HASH = "d786d200d8f3bad0b256c6f21d45fd8cf157a3cf1fe3e9eea17e754d015a6c7b"
V7_FIRST_HASH = "d36e038d8c9040bbbf25c339e5c6d4d7a40e81c4603bec8011210a13403230af"
V7_HASH = "6b711eb8a38d2063b4a4b5519ad255d7a6b082915074c0cd8f04c2e03c0edcd5"
V8_HASH = "7fa956819829737f2476ef600077ec6574abfcd3dc6ca5cf5b8595b4a3bdec2f"
V9_HASH = "03a4906f29a5eeede0be79b26da1ddd192f6d42ba5b0a0edb22d217eff273fa5"
V10_HASH = "8c3f125d3251e813f55e7d3069e160d2ca850ca670a81d7d200410df26c78765"
V11_HASH = "7a65048c5a41d4daed84f9aef26bcbb82f065335ad24773ca4d1cb5b09b9bbf0"
V12_HASH = "bdbf8a9fd21057a5cf40ce725548208d56a1f1a784edf043d4f9a0e7500f2355"
V13_HASH = "f74e3ccd254b791a95b46d42b44c915bdefb2aa788966654c90a806d492c452b"
V14_HASH = "b180b95d73fe86ee8bfdca2b3ebd575da98e2fea2acce1b983b56b3f5c8dc424"
V15_CRASH_HASH = "307774ea1cb8a031e69e658ed9e40b1a48ca567c71b6c8cb8fb1ba9544738df0"
GEOMETRY_STATE_RVA, GEOMETRY_SLOTS, GEOMETRY_STRIDE = 0x1385E00, 48, 40
ROOM_CODE, ROOM_CAPACITY = 0x9EC1CC, 3268
TIME_CODE = 0x9EC800
ECHO_CODE, ECHO_CAPACITY = 0x69A290, 5000
CAVE, CAPACITY = 0x94FC78, 3032


def make(root):
    _, baseline = make_v5(root)
    if sha(baseline) != V5_HASH:
        raise ValueError("Expected the verified v5 executable")
    image = bytearray(baseline)
    code = read_stub((root / "audio-spatial.obj").read_bytes())
    if not 44 <= len(code) <= CAPACITY:
        raise ValueError("Audio code exceeds the audited executable region")
    offsets = struct.unpack_from("<11I", code)
    if any(not 44 <= entry < len(code) for entry in offsets):
        raise ValueError("Invalid native audio entry table")
    (initial, update, negotiate, mix, mode, _, _, submit,
     keep_room_source, mark_room_source, refresh_room_source) = (CAVE + entry for entry in offsets)

    def write(address, old, new):
        offset = address - TEXT_VA + TEXT_RAW
        if len(old) != len(new) or image[offset:offset + len(old)] != old:
            raise ValueError(f"Unexpected bytes at {address:#x}")
        image[offset:offset + len(old)] = new

    def redirect(address, expected, target, opcode=0xE8):
        old = bytes.fromhex(expected)
        replacement = bytes([opcode]) + jump(address, target)[1:]
        write(address, old, replacement.ljust(len(old), b"\x90"))

    write(CAVE, b"\xcc" * len(code), code)
    room_code = read_stub((root / "audio-interiors.obj").read_bytes())
    if not 28 < len(room_code) <= TIME_CODE - ROOM_CODE:
        raise ValueError("Room acoustics exceed their executable region")
    shared, initial_region, update_region, refresh_region, initial_boundary, update_boundary, motion = (
        struct.unpack_from("<7I", room_code)
    )
    if shared != 28 or not all(28 <= entry < len(room_code) for entry in
                               (initial_region, update_region, refresh_region, initial_boundary,
                                update_boundary, motion)):
        raise ValueError("Unexpected room acoustics offsets")
    write(ROOM_CODE, len(room_code) * b"\xcc", room_code)
    redirect(0x96E68E, "e8 bd d6 ff ff", ROOM_CODE + initial_region)
    redirect(0x9707B9, "e8 92 b5 ff ff", ROOM_CODE + refresh_region)
    redirect(0x970855, "e8 f6 b4 ff ff", ROOM_CODE + update_region)
    redirect(0x96E66A, "e8 71 d6 ff ff", ROOM_CODE + initial_boundary)
    redirect(0x970846, "e8 95 b4 ff ff", ROOM_CODE + update_boundary)

    time_code = read_stub((root / "audio-timing.obj").read_bytes())
    if not 28 < len(time_code) <= ROOM_CODE + ROOM_CAPACITY - TIME_CODE:
        raise ValueError("Audio timing exceeds its executable region")
    time_entries = struct.unpack_from("<7I", time_code)
    if any(not 28 <= entry < len(time_code) for entry in time_entries):
        raise ValueError("Invalid audio timing entry table")
    (countdown, cut_boundary, dispatch_pending, distance_origin,
     authored_distance, publish_request, wait_for_request) = time_entries
    write(TIME_CODE, len(time_code) * b"\xcc", time_code)
    redirect(0x6C71F6, "e8 7a e7 d3 ff", TIME_CODE + countdown)
    redirect(0x627162, "d9 ee d9 99 98 00 00 00", TIME_CODE + cut_boundary)
    redirect(0x97CF86, "e8 55 ff ff ff", TIME_CODE + dispatch_pending)
    redirect(0x97BD39, "83 c4 08 33 f6", TIME_CODE + publish_request, 0xE9)
    redirect(0x97B83B, "6a 03 ff d6 83 3d ec db c2 00 00", TIME_CODE + wait_for_request, 0xE9)
    write(0x97CF2F, bytes.fromhex("b8 01 00 00 00 31 43 18 31 43 1c"), 11 * b"\x90")
    redirect(0x96CB98, "8b 9d 64 ff ff ff 85 db", TIME_CODE + distance_origin, 0xE9)
    for address, before, operation in (
        (0x96CBA6, "d8 a7 1c 01 00 00", "d8 61 04"),
        (0x96CBAE, "d8 a7 18 01 00 00", "d8 21"),
        (0x96CBB7, "d8 a7 20 01 00 00", "d8 61 08"),
    ):
        write(address, bytes.fromhex(before), bytes.fromhex(operation).ljust(6, b"\x90"))
    for address, before in (
        (0x96E4B4, "e8 17 f7 ff ff"), (0x96E4C8, "e8 03 f7 ff ff"),
        (0x9707F7, "e8 d4 d3 ff ff"), (0x97081C, "e8 af d3 ff ff"),
    ):
        redirect(address, before, TIME_CODE + authored_distance)

    echo_code = read_stub((root / "audio-reflections.obj").read_bytes())
    if not 16 < len(echo_code) <= ECHO_CAPACITY:
        raise ValueError("Echo code exceeds its executable region")
    echo_init, echo_shutdown, echo_reset, echo_space = struct.unpack_from("<4I", echo_code)
    if any(not 16 < entry < len(echo_code) for entry in (echo_init, echo_shutdown, echo_reset, echo_space)):
        raise ValueError("Invalid reflection entry table")
    write(ECHO_CODE, len(echo_code) * b"\xcc", echo_code)
    redirect(0x97B3E0, "a1 b8 c4 27 01 8b 10 68 d0 c4 27 01 50 8b 42 18 ff d0", ECHO_CODE + echo_init)
    redirect(0x97B552, "a1 b8 c4 27 01 8b 08 8b 51 18 68 d0 c4 27 01 50 ff d2", ECHO_CODE + echo_init)
    redirect(0x97B86B, "a1 b8 c4 27 01 8b 08 8b 51 1c 50 ff d2", ECHO_CODE + echo_shutdown)
    redirect(0x97A4F5, "89 81 90 b8 27 01", ECHO_CODE + echo_reset)
    redirect(0x97A57E, "89 81 90 b8 27 01", ECHO_CODE + echo_reset)
    redirect(0x96E65C, "e8 1f f6 ff ff", initial)
    redirect(0x970836, "e8 45 d4 ff ff", update)
    redirect(0x97B0D0, "ff 15 70 0c 71 01", negotiate)
    redirect(0x97AACB, "ff 15 74 0c 71 01", mix)
    redirect(0x978893, "e8 f2 42 a9 ff", mode)
    redirect(0x978A52, "e8 33 41 a9 ff", mode)
    redirect(0x97AAE8, "51 8b 8d 08 ff ff ff", submit, 0xE9)
    redirect(0x96E751, "80 7d fc 00 75 0a 80 7d ff 00 0f 84 9c 00 00 00", keep_room_source, 0xE9)
    redirect(0x96E787, "8a 4d fb 0f b6 55 fa", mark_room_source, 0xE9)
    redirect(0x9708FE, "80 3d 0f f9 23 01 00", refresh_room_source, 0xE9)
    write(0x97A905, bytes.fromhex("00 01 00 00"), bytes.fromhex("48 01 00 00"))

    pe, = struct.unpack_from("<I", image, 0x3C)
    section_count, = struct.unpack_from("<H", image, pe + 6)
    opt_size, = struct.unpack_from("<H", image, pe + 20)
    sections = pe + 24 + opt_size
    state_section = sections + (section_count - 1) * 40
    if (image[state_section:state_section + 8] != b".re4time" or
            struct.unpack_from("<4I", image, state_section + 8) != (0x9000, 0x137D000, 0, 0)):
        raise ValueError("Unexpected state section layout")
    state_size, state_rva = struct.unpack_from("<2I", image, state_section + 8)
    alignment, = struct.unpack_from("<I", image, pe + 24 + 32)
    size_of_image, = struct.unpack_from("<I", image, pe + 24 + 56)
    if alignment != 0x1000 or size_of_image != state_rva + state_size:
        raise ValueError("Unexpected state section alignment")
    geometry_end = GEOMETRY_STATE_RVA + GEOMETRY_SLOTS * GEOMETRY_STRIDE
    new_image_size = (geometry_end + alignment - 1) & -alignment
    struct.pack_into("<I", image, state_section + 8, new_image_size - state_rva)
    struct.pack_into("<I", image, pe + 24 + 56, new_image_size)
    omit_relocated_operands(image, state_section - 40, pe + 24 + 96 + 5 * 8,
                            (0x97B0D2, 0x97AACD, 0x970900, 0x97B3E1, 0x97B3E8,
                             0x97B553, 0x97B55D, 0x97B86C, 0x97A4F7, 0x97A580, 0x97B841))
    struct.pack_into("<I", image, pe + 24 + 64, checksum(image)[1])
    stored, calculated = checksum(image)
    if stored != calculated:
        raise ValueError("Audio revision failed PE checksum verification")
    return baseline, image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "apply", "verify", "restore-v14", "restore-v13", "restore-v12", "restore-v11",
                                          "restore-v10", "restore-v9", "restore-v8",
                                          "restore-v7", "restore-v6", "restore-v5"))
    parser.add_argument("exe", type=Path)
    args = parser.parse_args()
    baseline, image = make(Path(__file__).resolve().parent)
    if args.action == "stage":
        with args.exe.open("xb") as output:
            output.write(image)
    elif args.action == "apply":
        current = args.exe.read_bytes()
        prior_hashes = (V15_CRASH_HASH, V14_HASH, V13_HASH, V12_HASH, V11_HASH, V10_HASH, V9_HASH, V8_HASH, V7_HASH,
                        V7_FIRST_HASH, V6_HASH, PREVIEW_HASH)
        previous = current if sha(current) in prior_hashes else baseline
        install(args.exe, previous, image)
    elif args.action in ("restore-v14", "restore-v13", "restore-v12", "restore-v11", "restore-v10", "restore-v9",
                         "restore-v8", "restore-v7", "restore-v6"):
        if args.action == "restore-v14":
            filename, expected, revision = "bio4.native-v14-stage.exe", V14_HASH, "v14"
        elif args.action == "restore-v13":
            filename, expected, revision = "bio4.native-v13-stage.exe", V13_HASH, "v13"
        elif args.action == "restore-v12":
            filename, expected, revision = "bio4.native-v12-stage.exe", V12_HASH, "v12"
        elif args.action == "restore-v11":
            filename, expected, revision = "bio4.native-v11-stage.exe", V11_HASH, "v11"
        elif args.action == "restore-v10":
            filename, expected, revision = "bio4.native-v10-stage.exe", V10_HASH, "v10"
        elif args.action == "restore-v9":
            filename, expected, revision = "bio4.native-v9-verify.exe", V9_HASH, "v9"
        elif args.action == "restore-v8":
            filename, expected, revision = "bio4.native-v8-test.exe", V8_HASH, "v8"
        elif args.action == "restore-v7":
            filename, expected, revision = "bio4.native-v7-dual-ray.exe", V7_HASH, "v7"
        else:
            filename, expected, revision = "bio4.native-v6-final.exe", V6_HASH, "v6"
        old = (Path(__file__).resolve().parent / filename).read_bytes()
        if sha(old) != expected:
            raise ValueError(f"Expected the verified {revision} rollback image")
        current = args.exe.read_bytes()
        install(args.exe, current if sha(current) == V15_CRASH_HASH else image, old)
        print(f"Version: {revision} audio, SHA-256:", sha(args.exe.read_bytes()))
        return
    elif args.action == "restore-v5":
        install(args.exe, image, baseline)
    actual = args.exe.read_bytes()
    if actual not in (baseline, image):
        raise ValueError("Unexpected installed build")
    print("Version:", "v15 positional gain and moving occlusion" if actual == image else "v5",
          "SHA-256:", sha(actual))


if __name__ == "__main__":
    main()
