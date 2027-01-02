#!/usr/bin/env python3
"""Copies what the Godot version shares with the game into godot/baked/: pictures of the effects, the sky, what the HUD
and the screens draw with, sounds and music. Nothing there is committed. Needs pillow."""

import os
import re
import shutil

from PIL import Image, ImageDraw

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


def screens(out):
    """What the HUD and the screens draw with: the atlas, and the few pictures of models they have. They read these
    themselves, so Godot must leave them as they are: hence the extra ending."""
    os.makedirs(os.path.join(out, "models"))
    for name in ("atlas.png", "atlas.txt"):
        shutil.copy(os.path.join(BAKED, name), os.path.join(out, name + ".bin"))
    models, sheets = os.path.join(BAKED, "models"), []
    with open(os.path.join(models, "models.txt"), encoding="ascii") as f:
        for line in f:
            part = line.split()
            name = part[0] if part else ""
            to = os.path.join(out, "models", name + ".png.bin")
            if name.startswith(("top_", "recorder_")) or name == "planet_moon":
                shutil.copy(os.path.join(models, name + ".png"), to)
                sheets.append(line)
            elif name.startswith("player_"):  # level, with its nose up: the middle bank of the first heading
                w, h, columns, headings, banks = int(part[1]), int(part[2]), int(part[4]), int(part[5]), int(part[7])
                at = banks // 2 * headings
                with Image.open(os.path.join(models, name + ".png")) as img:
                    x, y = at % columns * w, at // columns * h
                    img.convert("RGBA").crop((x, y, x + w, y + h)).save(to, "PNG")
                sheets.append("%s %d %d %s 1 1 360 1\n" % (name, w, h, part[3]))
    with open(os.path.join(out, "models", "models.txt.bin"), "w", encoding="ascii", newline="\n") as f:
        f.writelines(sheets)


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
    wanted = {n: b for n, b in boxes.items() if n.startswith("pu_") or n in ("fx_shield", "fx_laser")}
    wanted = {n: atlas.crop((x, y, x + w, y + h)) for n, (x, y, w, h) in wanted.items()}
    scales = {"disc": 2, "cone": 2}  # pixels a unit, where it isn't the atlas's
    big = Image.new("RGBA", (512, 512), (255, 255, 255, 0))
    ImageDraw.Draw(big).ellipse((0, 0, 511, 511), fill=(255, 255, 255, 255))
    wanted["disc"] = big.resize((128, 128), Image.LANCZOS)
    cone = Image.new("RGBA", (256, 256), (255, 255, 255, 0))  # light from a point at the top, fainter further away
    for y in range(256):
        half = y / 255 * 127
        for x in range(256):
            edge = min(max(half - abs(x - 127.5), 0), 1)
            cone.putpixel((x, y), (255, 255, 255, round(255 * edge * (1 - 0.87 * y / 255))))
    wanted["cone"] = cone
    # The game's own font, out of the table in the renderer, for words on the field.
    with open(os.path.join(ROOT, "src", "platform", "renderer.cpp"), encoding="utf-8") as f:
        glyphs = re.findall(r"^    \{'(\\?.)', \{((?:0x[0-9A-F]{2}(?:, )?){7})\}\},$", f.read(), re.M)
    dot = 8
    for letter, rows in glyphs:
        img = Image.new("RGBA", (5 * dot, 7 * dot), (255, 255, 255, 0))
        for y, bits in enumerate(int(r, 16) for r in rows.split(", ")):
            for x in range(5):
                if bits >> (4 - x) & 1:
                    img.paste((255, 255, 255, 255), (x * dot, y * dot, (x + 1) * dot, (y + 1) * dot))
        name = "letter_%d" % ord(letter[-1])
        wanted[name] = img
        scales[name] = dot
    sprites, places = pack(wanted, 1024)
    sprites.save(os.path.join(OUT, "sprites.png"))
    note(1, places, lambda name: scales.get(name, scale))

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

    with open(os.path.join(OUT, "pictures.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("".join("%s\n" % line for line in lines))
    planets = sorted(n[:-4] for n in os.listdir(models) if n.startswith("planet_") and n.endswith(".png") and n != "planet_gas_ring.png")
    for name in planets:
        shutil.copy(os.path.join(models, name + ".png"), OUT)
    screens(os.path.join(OUT, "screens"))
    for name in ("backdrop", "stars_far", "stars_near", "icon"):
        shutil.copy(os.path.join(BAKED, name + ".png"), OUT)
    # These are looked at from far off and at a slant, which needs smaller copies of them. Godot fills in the rest.
    for name in ["backdrop", "stars_far", "stars_near"] + planets:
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
    print("%d pictures" % len(lines))


if __name__ == "__main__":
    main()
