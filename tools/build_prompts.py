"""Reconstruct and check the PlayStation artwork against the release inputs."""
import argparse
import csv
import hashlib
import io
import json
import os
from functools import lru_cache
from pathlib import Path
import subprocess

from PIL import Image, ImageDraw
from build_release import ROOT, LOADER_SOURCES, RELEASE_LOADER_EPOCH, write_prompt_data

INPUT = ROOT / "src" / "prompts"
OUTPUT = ROOT / "dist" / "ps-dev"


def records(name):
    with (INPUT / name).open(encoding="utf8") as f:
        yield from csv.DictReader(f, delimiter="\t")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def extract(folder, reader, cache, originals):
    """Read only selected subresources. Verify each container before unpacking."""
    current = None
    for row in records("assets.tsv"):
        if (row["profile"] == "PS") == originals:
            continue
        path = folder / row["path"]
        dst = cache / row["sha256"]
        if dst.exists() and digest(dst.read_bytes()) == dst.name:
            continue
        if current != path:
            if digest(path.read_bytes()) != row["container"]:
                raise ValueError(f"Unexpected input {path}")
            data = (subprocess.check_output([reader, path]) if path.suffix == ".lfs"
                    else path.read_bytes())
            current = path
        start = int(row["offset"])
        part = data[start:start+int(row["bytes"])]
        if digest(part) != dst.name:
            raise ValueError(f"Invalid texture at {path} + {start}")
        dst.write_bytes(part)


def scaled(image, size):
    return image.resize(size, Image.Resampling.LANCZOS)


def manual(source):
    # The same controller is printed in nine different lessons. Reuse its
    # neutral parts and retain each lesson's highlighted controls. Align
    # centerlines before slicing. Leave the localized captions untouched.
    neutral = source("1e").crop((0, 0, 728, 702))
    right = (437, 528, 545, 637)
    neutral.paste(source("3c").crop(right), right)
    left, pad = (255, 527, 364, 638), (165, 444, 275, 556)
    lt, rt = (180, 298, 277, 357), (530, 292, 626, 358)
    square, cross = (501, 463, 574, 537), (545, 503, 612, 572)
    lb, rb = (163, 345, 281, 398), (520, 345, 638, 398)
    parts = {"1b": (rt, pad, left), "1c": (lt, pad, left),
             "1d": (lt, rt, pad, left, square, cross), "1e": (right,),
             "3b": (rt, cross), "3c": (square,), "3d": (lb, rb),
             "9b": (rb,), "9c": (square,)}
    # Mask the union of the two silhouettes. Transparent padding in the
    # booklet tiles means keep the original paper pixel at draw preparation.
    mask = Image.new("L", neutral.size)
    ImageDraw.Draw(mask).polygon([
        (78,550),(88,501),(110,434),(143,377),(181,323),(193,289),
        (259,289),(273,303),(291,317),(309,324),(328,314),(476,314),(492,326),
        (514,316),(534,289),(605,289),(626,324),(666,380),(694,442),
        (717,527),(725,605),(708,665),(670,700),(596,700),(520,652),
        (487,640),(445,630),(381,630),(336,641),(274,650),(200,700),
        (131,700),(87,666),(78,619)], fill=255)
    for name, highlights in parts.items():
        dest = neutral.copy()
        dy = {"1b": -1, "1c": 1, "3d": 1, "9c": 1}.get(name, 0)
        for x, y, u, v in highlights:
            dest.paste(source(name).crop((x, y+dy, u, v+dy)), (x, y))
        masked = Image.new("RGBA", dest.size)
        masked.paste(dest, mask=mask)
        yield name, masked


def pieces(kind, image, height):
    if kind == "option":
        # Layouts II and III have a different upper connector and button map.
        for j in range(3):
            y = 545*j
            x1, x2 = (471, 799) if not j else (470, 727)
            for l, t, r, b in [(x1, 72 if not j else 51, x2, 118),
                               (x1, 118, 848 if j else 799, 195), (x1, 195, 848, 199), (428, 199, 848, 389),
                               (610, 389, 707, 419), (710, 389, 847, 448)]:
                yield l, y+t, image.crop((l, y+t, r, y+b))
    elif kind == "guide":
        for box in [(518, 117, 794, 154), (486, 154, 797, 240),
                    (433, 240, 846, 319), (425, 319, 848, 436),
                    (736, 436, 846, 459)]:
            yield *box[:2], image.crop(box)
    elif kind != "example":
        # Some editions store two translated booklets in one texture.
        for page in range(0, height, 2160):
            for l, t, r, b in [(165, 288, 295, 319), (510, 288, 639, 319),
                               (136, 319, 666, 381), (106, 381, 698, 440),
                               (80, 440, 725, 628), (80, 628, 313, 700),
                               (491, 628, 725, 700)]:
                for y in range(t, b, 64):
                    for x in range(l, r, 64):
                        tile = image.crop((x,y,min(r,x+64),min(b,y+64)))
                        if tile.getbbox():
                            yield x, page+y, tile


def pack(cache, out):
    @lru_cache(maxsize=2)
    def read(sha):
        data = (cache / sha).read_bytes()
        if digest(data) != sha:
            raise ValueError(f"Unexpected texture {sha}")
        return Image.open(io.BytesIO(data)).convert("RGBA")

    sprites, targets, small = {}, {}, {}

    def add(key, bounds, x, y, image):
        _, _, width, height = key
        l, t, r, b = bounds
        w, h = image.size
        if not (0 <= l <= x < x+w <= r <= width and 0 <= t <= y < y+h <= b <= height):
            raise ValueError((key, bounds, x, y, w, h))
        spans = targets.setdefault(key, [])
        for left, top, right, bottom, *_ in spans:
            if left < r and l < right and top < b and t < bottom:
                raise ValueError(("Overlapping windows", key, bounds, left, top, right, bottom))
        sprite = (digest(image.tobytes()), w, h)
        sprites.setdefault(sprite, image)
        spans.append((*bounds, x, y, sprite))

    for row in sorted(records("layout.tsv"), key=lambda row: row["donor"]):
        sha, length, width, height, name, *c = row.values()
        l,t,r,b,x,y,u,v = map(int, c[:8])
        if not (l <= x < u <= r and t <= y < v <= b):
            raise ValueError(row)
        image = read(row["donor"]).crop(tuple(map(int, c[9:])))
        ink = image.getchannel("A").point(lambda a: 255 if a >= 32 else 0).getbbox()
        if not ink:
            raise ValueError(row)
        image = image.crop(ink)
        # Fit visible ink with a single scale, preserving the original center.
        scale = min((u-x) / image.width, (v-y) / image.height)
        w, h = round(image.width * scale), round(image.height * scale)
        dx, dy = (x+u-w)//2, (y+v-h)//2
        if min(w, h) < 8 or max(abs(2*dx+w-x-u), abs(2*dy+h-y-v)) > 1:
            raise ValueError(row)
        add((int(length), sha, int(width), int(height)),
            (max(l,x-1),max(t,y-1),min(r,u+1),min(b,v+1)), dx, dy, scaled(image,(w,h)))
        if name not in small or image.width > small[name].width:
            small[name] = image
    if len(targets) != 120 or sum(map(len,targets.values())) != 235 or len(small) != 15:
        raise ValueError("Incomplete layout")

    plates = json.loads((INPUT / "plates.json").read_text())
    images = dict(manual(lambda name: read(plates[name])))
    for kind, size in [("option", (1280,1635)), ("guide", (1280,1440))]:
        src = read(plates[kind])
        images[kind] = scaled(src, size)
    button = dict(x="square", a="cross", b="circle", l="l2", r="r2", s="l1")
    for row in records("diagrams.tsv"):
        sha, resource, kind, length, width, height, labels = row.values()
        key = (int(length), sha, int(width), int(height))
        for x, y, part in pieces(kind, images.get(kind), key[-1]):
            add(key, (x,y,x+part.width,y+part.height), x,y,part)
        for tag, cx, cy, size in json.loads(labels):
            # Restore only the printed button, not the adjacent localized text.
            icon = small[button[tag]]
            w, h = (size+2, 20) if tag == "s" else (size, size)
            x, y = cx-w//2, cy-h//2
            box = (x,y,x+w,y+h)
            backing = read(sha).crop((x-1,y,x,y+h)).resize((w,h))
            factor = min(w/icon.width, h/icon.height)
            glyph = scaled(icon, (round(icon.width*factor), round(icon.height*factor)))
            backing.alpha_composite(glyph, ((w-glyph.width)//2, (h-glyph.height)//2))
            add(key, box, x,y,backing)
    if len(targets) != 220:
        raise ValueError("Incomplete diagrams")

    atlas = Image.new("RGBA", (2048,2048))
    positions = {}
    x = y = shelf = 0
    for sprite in sorted(sprites, key=lambda s: (-s[2], -s[1], s[0])):
        _, w, h = sprite
        if x+w > atlas.width:
            x, y, shelf = 0, y+shelf, 0
        if y+h > atlas.height:
            raise ValueError("Atlas overflow")
        positions[sprite] = x,y
        atlas.paste(sprites[sprite], (x,y))
        x += w
        shelf = max(h, shelf)
    atlas = atlas.crop((0,0,atlas.width,y+shelf))
    stream = io.BytesIO()
    atlas.save(stream, "PNG", compress_level=9)
    payload = stream.getvalue()
    (out / "atlas.png").write_bytes(payload)
    layout = out / "atlas-layout.inc"
    with layout.open("w", encoding="ascii", newline="\n") as f:
        print("constexpr Cell cells[] = {", file=f)
        for key in sorted(targets):
            for *coords, sprite in targets[key]:
                span = [*coords, *positions[sprite], *sprite[1:]]
                print("    {" + ",".join(map(str, span)) + "},", file=f)
        print("};\nconstexpr Target targets[] = {", file=f)
        start = 0
        for key in sorted(targets):
            length, sha, width, height = key
            count = len(targets[key])
            sha_list = ",".join(map(str, bytes.fromhex(sha)))
            print(f"    {{{length},{width},{height},{start},{count},{{{sha_list}}}}},", file=f)
            start += count
        print("};", file=f)
    write_prompt_data(layout, out / "atlas.png", out / "ps-data.inc")
    for artifact in (layout, out / "atlas.png"):
        if artifact.read_bytes() != (INPUT / artifact.name).read_bytes():
            raise ValueError(f"{artifact.name} differs from the release input")
    print(f"{len(sprites)} unique pieces, {len(targets)} texture signatures, {len(payload):,} PNG bytes")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pack", type=Path, help="Extracted PS folder containing BIO4")
    parser.add_argument("--originals", type=Path, help="Installed game folder containing BIO4")
    parser.add_argument("--reader", type=Path, help="LFS decoder with raw stdout")
    parser.add_argument("--clang", default="i686-w64-mingw32-clang++")
    parser.add_argument("--pack-only", action="store_true")
    args = parser.parse_args()
    cache = OUTPUT / "cache"
    cache.mkdir(parents=True, exist_ok=True)
    for folder, original in [(args.pack, False), (args.originals, True)]:
        if folder:
            if not args.reader:
                parser.error("--reader required for extraction")
            extract(folder, args.reader.resolve(), cache, original)
    pack(cache, OUTPUT)
    if args.pack_only:
        return
    source = ROOT / "src" / "options"
    inputs = [source / name for name in LOADER_SOURCES]
    subprocess.run([args.clang, "-std=c++17", "-shared", "-static", "-O2", "-Wall", "-Wextra",
                    "-Werror", "-s", "-Wl,--kill-at", "-DELP_PS_PROMPTS", "-I", OUTPUT, *inputs,
                    "-lbcrypt", "-o", OUTPUT / "dinput8.dll"], check=True,
                   env={**os.environ, "SOURCE_DATE_EPOCH": RELEASE_LOADER_EPOCH})


if __name__ == "__main__":
    main()
