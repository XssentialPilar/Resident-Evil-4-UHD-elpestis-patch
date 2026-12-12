"""Preserve transition timing and balance the task scheduler's suspend calls."""

import struct

from display_patch import TEXT_RAW, TEXT_VA, jump, read_stub
from frame_pacing_patch import CAVE as FRAME_CAVE, CAVE_LIMIT, FRAME_TABLE
from pe import checksum, sha


BASELINE_SHA = "980b10098470ca9dc92fec6bc8a26b3e3332d9880e9bd847ebeae297a59fc509"
CAVE = CAVE_LIMIT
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
    frame_exit = FRAME_CAVE + FRAME_TABLE.unpack_from(image, FRAME_CAVE - TEXT_VA + TEXT_RAW)[-1]
    if not FRAME_CAVE + FRAME_TABLE.size <= frame_exit <= CAVE - 5:
        raise ValueError("Frame clock exit outside reserved code space")
    replace(frame_exit, jump(frame_exit, 0x654AD5), jump(frame_exit, CAVE + commit))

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
