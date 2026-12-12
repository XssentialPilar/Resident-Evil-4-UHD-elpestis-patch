"""Preserve transition timing and balance the task scheduler's suspend calls."""

import struct

from display_patch import TEXT_RAW, TEXT_VA, jump, read_stub
from pe import checksum, sha


BASELINE_SHA = "68afde6921fe428b1e2d660cedc945456f627785b51b2f6cf51c8764296e3a17"
CAVE = 0x749920
CAVE_END = 0x749B00


def apply(baseline, stub):
    if sha(baseline) != BASELINE_SHA:
        raise ValueError("Expected the verified acoustic engine baseline")
    image = bytearray(baseline)
    code = read_stub(stub)
    if not 12 < len(code) <= CAVE_END - CAVE:
        raise ValueError("Room transition routines exceed their reserved code space")
    _, pace, commit = struct.unpack_from("<3I", code)
    if not all(12 <= entry < len(code) for entry in (pace, commit)):
        raise ValueError("Invalid room transition entry offsets")

    def replace(address, before, after):
        offset = address - TEXT_VA + TEXT_RAW
        if len(before) != len(after) or image[offset:offset + len(before)] != before:
            raise ValueError(f"Unexpected instructions at {address:#x}")
        image[offset:offset + len(after)] = after

    replace(CAVE, b"\xcc" * len(code), code)
    replace(0x654A5F, bytes.fromhex("e9 2b 21 0f 00"), jump(0x654A5F, CAVE + pace))
    replace(0x7497D4, bytes.fromhex("e9 fc b2 f0 ff"), jump(0x7497D4, CAVE + commit))

    # Each suspend owns one hold until its matching signal. Frame duration
    # can change between the two calls, even on the same menu transition.
    replace(0x6C5702, bytes.fromhex("d9 41 70"), bytes.fromhex("d9 e8 90"))
    # Subtract one and wake only when the count reaches zero. Mask off the
    # sign bit so either representation of floating-point zero wakes the task.
    replace(
        0x6C5759,
        bytes.fromhex("d8 60 70 6a 00 d9 19 e8 82 8a d4 ff 84 c0 74 07"),
        bytes.fromhex("d9 e8 de e9 d9 19 8b 01 a9 ff ff ff 7f 75 08 90"),
    )

    pe, = struct.unpack_from("<I", image, 0x3C)
    struct.pack_into("<I", image, pe + 24 + 64, checksum(image)[1])
    if len(set(checksum(image))) != 1:
        raise ValueError("Room transition image checksum mismatch")
    return image
