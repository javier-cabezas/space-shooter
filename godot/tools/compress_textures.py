#!/usr/bin/env python3
"""Has Godot keep the textures of the models compressed on the graphics card: a quarter of the memory or less, and faster to
read. Run it after the first import, and then import again. Only the Lance, which is seen from close by, gets the better
kind, because it takes a minute a texture to make. The pictures of the sky would show bands, so they only get mipmaps."""

import glob
import os
import re

GODOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SKY = ("backdrop", "stars_far", "stars_near", "planet_ice")

files = glob.glob(os.path.join(GODOT, "models", "*.png.import"))
files += [os.path.join(GODOT, "baked", n + ".png.import") for n in SKY]
for path in files:
    with open(path, encoding="utf-8") as f:
        text = f.read()
    name = os.path.basename(path)
    sky = name.split(".")[0] in SKY
    fine = "true" if name.startswith("player_lance") else "false"
    for key, value in (("mode", 0 if sky else 2), ("high_quality", fine), ("normal_map", 1 if "_normal." in name else 2)):
        text = re.sub(r"(?m)^compress/%s=.*$" % key, "compress/%s=%s" % (key, value), text)
    text = re.sub(r"(?m)^detect_3d/compress_to=.*$", "detect_3d/compress_to=0", text)
    text = re.sub(r"(?m)^mipmaps/generate=.*$", "mipmaps/generate=true", text)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
print("%d textures" % len(files))
