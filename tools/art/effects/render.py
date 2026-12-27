#!/usr/bin/env python3
"""Makes the pictures of the shots, flashes, beams and explosions in assets/baked/effects/.

    pip install numpy scipy pillow imagequant
    python3 tools/art/effects/render.py [shots | blast name ...]

  * shots.png + shots.txt    what paint.py draws: shots, flashes, rings, smoke, beams
  * <blast>.png + blasts.txt  the frames of the explosions blast.py simulates, a sheet for each

With no names it makes everything; each blast takes a few minutes. They are committed, so a normal build
needs none of this. shots.txt is in the format of atlas.txt and blasts.txt in that of models.txt.
"""

import os
import sys
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "assets", "baked", "effects"))
COLUMNS = 6

SMALL = dict(n=96, count=20, steps=3, spread=0.19, expand=0.85, drag=0.945)
LARGE = dict(n=144, count=30, steps=2, spread=0.20, expand=0.85, drag=0.955)
BLASTS = {
    "blast_small_0": dict(SMALL, seed=1, pockets=16, size=0.070, rough=0.7, kick=0.055, swirl=0.6, cool=0.026, thick=1.6),
    "blast_small_1": dict(SMALL, seed=5, pockets=22, size=0.060, rough=0.9, kick=0.080, swirl=0.9, cool=0.021, thick=1.6),
    "blast_small_2": dict(SMALL, seed=9, pockets=19, size=0.065, rough=0.8, kick=0.070, swirl=0.8, cool=0.023, thick=1.6),
    "blast_large_0": dict(LARGE, seed=3, pockets=30, size=0.055, rough=0.9, kick=0.075, swirl=0.8, cool=0.018, thick=1.7),
    "blast_large_1": dict(LARGE, seed=12, pockets=36, size=0.052, rough=0.9, kick=0.085, swirl=0.9, cool=0.018, thick=1.7),
}


def render_blast(name):
    import imagequant
    import numpy as np
    from PIL import Image

    import blast
    spec = BLASTS[name]
    n, count = spec["n"], spec["count"]
    sheet = Image.new("RGBA", (n * COLUMNS, n * -(-count // COLUMNS)))
    for i, frame in enumerate(blast.frames(**spec)):
        sheet.paste(Image.fromarray(np.round(frame * 255).astype(np.uint8), "RGBA"), (i % COLUMNS * n, i // COLUMNS * n))
    packed = imagequant.quantize_pil_image(sheet, dithering_level=0.8, max_colors=256)
    packed.save(os.path.join(OUT, name + ".png"), optimize=True)
    return name


def write_blasts():
    with open(os.path.join(OUT, "blasts.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("# as models.txt, with a frame of the explosion for each heading\n")
        for name, s in BLASTS.items():
            f.write("%s %d %d 1 %d %d 360 1\n" % (name, s["n"], s["n"], COLUMNS, s["count"]))


def main():
    names = sys.argv[1:] or ["shots", *BLASTS]
    if unknown := [n for n in names if n != "shots" and n not in BLASTS]:
        sys.exit("no such effect: %s (there are shots, %s)" % (", ".join(unknown), ", ".join(BLASTS)))
    os.makedirs(OUT, exist_ok=True)
    if "shots" in names:
        import paint
        paint.write_atlas(OUT)
        print("painted shots", flush=True)
    blasts = [n for n in names if n != "shots"]
    if blasts:
        with ProcessPoolExecutor(max_workers=max((os.cpu_count() or 2) - 1, 1)) as pool:
            for name in pool.map(render_blast, blasts):
                print("simulated", name, flush=True)
    write_blasts()


if __name__ == "__main__":
    main()
