from pathlib import Path
import argparse
import struct
from pe import build as build_laa, checksum, install, sha
from display_patch import build as build_v1, read_stub, jump, BASE, TEXT_VA, TEXT_RAW

CAVE = 0x746b04
V1_HASH = "aea2419cb19220920e2ae5379c3d07b3d81156312712a64ee90e7af349172879"

def make(root):
    original = (root / "bio4.steam-original.exe").read_bytes()
    patched, _ = build_v1(original, read_stub((root / "display-refresh.obj").read_bytes()))
    if sha(patched) != V1_HASH:
        raise ValueError("Expected the verified first revision")
    previous = bytes(patched)
    native = read_stub((root / "video-options.obj").read_bytes())
    if len(native) > 512:
        raise ValueError("Video options stub exceeds reserved padding")
    discover, store, label, pace = (CAVE + value for value in struct.unpack_from("<4I",native))

    def write(address, before, after):
        offset = address - TEXT_VA + TEXT_RAW
        if len(before) != len(after) or patched[offset:offset+len(before)] != before:
            raise ValueError(f"Unexpected instructions at {address:#x}")
        patched[offset:offset+len(before)] = after

    def redirect(address, expected, target):
        before=bytes.fromhex(expected)
        write(address,before,jump(address,target)+b"\x90"*(len(before)-5))

    write(CAVE,b"\xcc"*len(native),native)
    redirect(0x746555,"33 f6 e8 ff b3 cb ff",discover)
    redirect(0x7465bb,"83 e6 01 8b 04",store)
    redirect(0x7450b2,"8b 8d f4 fe ff ff",label)
    redirect(0x654a5f,"eb 5f 74 fe ff ff",pace)
    # Preserve the engine's high-rate input path in auto mode as well.
    write(0x968437,bytes.fromhex("83 f8 3c 0f 85"),bytes.fromhex("83 f8 1e 0f 84"))
    pe, = struct.unpack_from("<I",patched,0x3c)
    struct.pack_into("<I",patched,pe+24+64,checksum(patched)[1])
    stored, calculated = checksum(patched)
    if stored != calculated:
        raise ValueError("PE checksum mismatch")
    return original, previous, patched

def main():
    parser=argparse.ArgumentParser(description="Install, verify or revert the selectable monitor mode.")
    parser.add_argument("action",choices=("stage","apply","verify","restore-v1","restore-laa","restore-steam"))
    parser.add_argument("exe",type=Path)
    args=parser.parse_args()
    original, previous, patched=make(Path(__file__).resolve().parent)
    if args.action=="stage":
        with args.exe.open("xb") as handle:
            handle.write(patched)
    elif args.action=="apply":
        install(args.exe,previous,patched)
    elif args.action=="restore-v1":
        install(args.exe,patched,previous)
    elif args.action=="restore-laa":
        install(args.exe,patched,build_laa(original))
    elif args.action=="restore-steam":
        install(args.exe,patched,original)
    content=args.exe.read_bytes()
    variants={sha(original):"Steam",sha(previous):"v1",sha(patched):"v2"}
    print("SHA-256:",sha(content),"mode:",variants.get(sha(content),"other"))

if __name__=="__main__":
    main()
