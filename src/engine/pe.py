"""Apply a reversible Large Address Aware header change to RE4 UHD 1.1.0."""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import os
from pathlib import Path
import struct
import tempfile

VANILLA = "19aed4af0ab06a748ff8744d45ac5580fcd6be6b6b7e944b1ab8822a00c8ee4a"
LAA = 0x0020

def sha(data):
    return hashlib.sha256(data).hexdigest()

def checksum(data):
    function = ctypes.WinDLL("imagehlp.dll", use_last_error=True).CheckSumMappedFile
    function.argtypes = (ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD),
                         ctypes.POINTER(wintypes.DWORD))
    function.restype = ctypes.c_void_p
    image = (ctypes.c_char * len(data)).from_buffer(data)
    header, calculated = wintypes.DWORD(), wintypes.DWORD()
    if not function(image, len(data), ctypes.byref(header), ctypes.byref(calculated)):
        raise ctypes.WinError(ctypes.get_last_error())
    return header.value, calculated.value

def build(original):
    if sha(original) != VANILLA:
        raise ValueError("Expected the audited Steam 1.1.0 image")
    pe, = struct.unpack_from("<I", original, 0x3C)
    if original[:2] != b"MZ" or original[pe:pe + 6] != b"PE\0\0\x4c\x01":
        raise ValueError("Expected a Win32 PE image")
    flags_offset, checksum_offset = pe + 22, pe + 24 + 64
    flags, = struct.unpack_from("<H", original, flags_offset)
    patched = bytearray(original)
    struct.pack_into("<H", patched, flags_offset, flags | LAA)
    struct.pack_into("<I", patched, checksum_offset, checksum(patched)[1])
    stored, calculated = checksum(patched)
    if stored != calculated:
        raise ValueError("PE checksum verification failed")
    differences = [i for i, (old, new) in enumerate(zip(original, patched)) if old != new]
    if any(i != flags_offset and not checksum_offset <= i < checksum_offset + 4 for i in differences):
        raise ValueError("Unexpected binary changes")
    print("PE differences:", ", ".join(f"{i:#x} {original[i]:02x}->{patched[i]:02x}" for i in differences))
    print(f"PE checksum: {stored:#x}")
    return patched

def install(exe, previous, desired):
    current = exe.read_bytes()
    if current == desired:
        return
    if current != previous:
        raise ValueError("Installed executable differs from the expected baseline")
    with tempfile.NamedTemporaryFile(mode="wb", dir=exe.parent, prefix=".re4-laa-", delete=False) as staging:
        stage = Path(staging.name)
        try:
            staging.write(desired)
            staging.flush()
            os.fsync(staging.fileno())
        except BaseException:
            staging.close()
            stage.unlink(missing_ok=True)
            raise
    try:
        if exe.read_bytes() != previous:
            raise ValueError("Executable changed during staging")
        os.replace(stage, exe)
    finally:
        stage.unlink(missing_ok=True)
    if exe.read_bytes() != desired:
        raise ValueError("Installed image differs from the verified image")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("apply", "restore", "verify"))
    parser.add_argument("exe", type=Path)
    parser.add_argument("backup", type=Path)
    args = parser.parse_args()
    if args.exe.resolve() == args.backup.resolve():
        raise ValueError("Backup and executable must be different files")
    current = args.exe.read_bytes()
    if args.action == "apply" and not args.backup.exists():
        if sha(current) != VANILLA:
            raise ValueError("Only the audited original may be backed up")
        with args.backup.open("xb") as handle:
            handle.write(current)
            handle.flush()
            os.fsync(handle.fileno())
    original = args.backup.read_bytes()
    patched = build(original)
    if args.action == "apply":
        install(args.exe, original, patched)
    elif args.action == "restore":
        install(args.exe, patched, original)
    final = args.exe.read_bytes()
    expected = (original, patched) if args.action == "verify" else (patched,) if args.action == "apply" else (original,)
    if final not in expected:
        raise ValueError("Installed image is neither the verified original nor the verified patch")
    print("Installed SHA-256:", sha(final))
    print("Large Address Aware:", final == patched)

if __name__ == "__main__":
    main()
