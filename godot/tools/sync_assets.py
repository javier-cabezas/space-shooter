#!/usr/bin/env python3
"""Copies what the Godot version shares with the game into godot/baked/: pictures of the effects, the HUD's sprites and
font, the sky, sounds and music. Nothing there is committed. Needs pillow."""

import os
import re
import shutil

from PIL import Image

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
BAKED = os.path.join(ROOT, "assets", "baked")
OUT = os.path.join(ROOT, "godot", "baked")


def regions(path):
    """name -> (x, y, w, h), and how many pixels make a unit."""
    found, scale = {}, 1
    with open(path, encoding="ascii") as f:
        for line in f:
            part = line.split()
            if part and part[0] == "scale":
                scale = float(part[1])
            elif len(part) == 5:
                found[part[0]] = tuple(int(v) for v in part[1:])
    return found, scale


def sheet(path, name):
    with open(path, encoding="ascii") as f:
        for line in f:
            part = line.split()
            if part and part[0] == name:
                return dict(w=int(part[1]), h=int(part[2]), scale=float(part[3]), columns=int(part[4]), frames=int(part[5]))
    raise KeyError(name)


def pack(pictures, width):
    """Rows of pictures, two pixels apart. Returns the sheet and where each went."""
    places, x, y, row = {}, 2, 2, 0
    for name, img in sorted(pictures.items(), key=lambda p: -p[1].height):
        if x + img.width + 2 > width:
            x, y, row = 2, y + row + 2, 0
        places[name] = (x, y, img.width, img.height)
        x, row = x + img.width + 2, max(row, img.height)
    out = Image.new("RGBA", (width, y + row + 2))
    for name, img in pictures.items():
        out.paste(img, places[name][:2])
    return out, places


def main():
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    os.makedirs(OUT)
    lines = []  # texture, name, x, y, w, h, pixels a unit

    def note(texture, places, scale):
        for name, box in sorted(places.items()):
            lines.append("%d %s %d %d %d %d %g" % (texture, name, *box, scale(name) if callable(scale) else scale))

    effects = os.path.join(BAKED, "effects")
    shutil.copy(os.path.join(effects, "shots.png"), os.path.join(OUT, "shots.png"))
    note(0, *regions(os.path.join(effects, "shots.txt")))

    atlas = Image.open(os.path.join(BAKED, "atlas.png")).convert("RGBA")
    boxes, scale = regions(os.path.join(BAKED, "atlas.txt"))
    wanted = {n: b for n, b in boxes.items() if n.startswith(("pu_", "face_")) or n in ("fx_shield", "fx_flame_blue")}
    wanted = {n: atlas.crop((x, y, x + w, y + h)) for n, (x, y, w, h) in wanted.items()}
    lance = sheet(os.path.join(BAKED, "models", "models.txt"), "player_lance")
    with Image.open(os.path.join(BAKED, "models", "player_lance.png")) as img:  # level, nose up: the third bank of five
        at = 2 * lance["frames"]
        x, y = at % lance["columns"] * lance["w"], at // lance["columns"] * lance["h"]
        wanted["life"] = img.convert("RGBA").crop((x, y, x + lance["w"], y + lance["h"]))
    sprites, places = pack(wanted, 2048)
    sprites.save(os.path.join(OUT, "sprites.png"))
    note(1, places, scale)

    frames = {}
    for name in ("blast_small_0", "blast_small_1", "blast_small_2", "blast_large_0", "blast_large_1"):
        s = sheet(os.path.join(effects, "blasts.txt"), name)
        with Image.open(os.path.join(effects, name + ".png")) as img:
            img = img.convert("RGBA")
            for i in range(s["frames"]):
                x, y = i % s["columns"] * s["w"], i // s["columns"] * s["h"]
                frames["%s_%d" % (name, i)] = img.crop((x, y, x + s["w"], y + s["h"]))
    blasts, places = pack(frames, 1500)
    blasts.save(os.path.join(OUT, "blasts.png"))
    note(2, places, 1)

    models = os.path.join(BAKED, "models")
    sky = {}
    nova = sheet(os.path.join(models, "models.txt"), "supernova")
    with Image.open(os.path.join(models, "supernova.png")) as img:
        img = img.convert("RGBA")
        for i in range(nova["frames"]):
            x, y = i % nova["columns"] * nova["w"], i // nova["columns"] * nova["h"]
            sky["nova_%d" % i] = img.crop((x, y, x + nova["w"], y + nova["h"]))
    with Image.open(os.path.join(models, "comet.png")) as img:
        sky["comet"] = img.convert("RGBA")
    packed, places = pack(sky, 2048)
    packed.save(os.path.join(OUT, "sky.png"))
    note(3, places, lambda name: nova["scale"] if name.startswith("nova") else 2)

    # The game's own font, out of the table in the renderer: cells of 6 x 8, sixteen in a row.
    with open(os.path.join(ROOT, "src", "platform", "renderer.cpp"), encoding="utf-8") as f:
        glyphs = re.findall(r"^    \{'(\\?.)', \{((?:0x[0-9A-F]{2}(?:, )?){7})\}\},$", f.read(), re.M)
    font = Image.new("RGBA", (16 * 6, -(-len(glyphs) // 16) * 8), (255, 255, 255, 0))
    for i, (_, rows) in enumerate(glyphs):
        for y, bits in enumerate(int(r, 16) for r in rows.split(", ")):
            for x in range(5):
                if bits >> (4 - x) & 1:
                    font.putpixel((i % 16 * 6 + x, i // 16 * 8 + y), (255, 255, 255, 255))
    font.save(os.path.join(OUT, "font.png"))
    with open(os.path.join(OUT, "pictures.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("".join("%s\n" % line for line in lines))
    with open(os.path.join(OUT, "font.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("".join(c[-1] for c, _ in glyphs))

    shutil.copy(os.path.join(models, "planet_ice.png"), OUT)
    for name in ("backdrop", "stars_far", "stars_near", "icon"):
        shutil.copy(os.path.join(BAKED, name + ".png"), OUT)
    # These are looked at from far off and at a slant, which needs smaller copies of them. Godot fills in the rest.
    for name in ("backdrop", "stars_far", "stars_near", "planet_ice"):
        with open(os.path.join(OUT, name + ".png.import"), "w", encoding="ascii") as f:
            f.write('[remap]\n\nimporter="texture"\ntype="CompressedTexture2D"\n\n'
                    "[params]\n\nmipmaps/generate=true\ndetect_3d/compress_to=0\n")
    # Godot would compress these once it sees them in 3D, and the HUD draws from them too.
    for name in ("shots", "sprites", "blasts", "sky"):
        with open(os.path.join(OUT, name + ".png.import"), "w", encoding="ascii") as f:
            f.write('[remap]\n\nimporter="texture"\ntype="CompressedTexture2D"\n\n[params]\n\ndetect_3d/compress_to=0\n')
    # The mixer reads these itself, so Godot must leave them as they are: hence the extra ending.
    for folder in ("sounds", "music"):
        os.makedirs(os.path.join(OUT, folder))
        for name in sorted(os.listdir(os.path.join(BAKED, folder))):
            shutil.copy(os.path.join(BAKED, folder, name), os.path.join(OUT, folder, name + ".bin"))
    print("%d pictures, %d letters" % (len(lines), len(glyphs)))


if __name__ == "__main__":
    main()
