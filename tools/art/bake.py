#!/usr/bin/env python3
"""Bake assets/src/**/*.svg into the PNGs the game loads (assets/baked/).

  * sprites/*.svg      -> rendered at SCALE x with resvg, then packed into
                          atlas.png + atlas.txt by the atlas_baker tool
  * backgrounds/*.svg  -> rendered at SCALE x as standalone PNGs

Usage:
    python3 tools/art/bake.py --resvg /path/to/resvg --baker build/.../atlas_baker

The baked output is committed, so a normal game build needs neither Python nor
resvg. Re-run this after changing any art source.
"""

import argparse
import glob
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCALE = 2


def render(resvg, src, dst, scale):
    subprocess.run([resvg, "--zoom", str(scale), src, dst], check=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--resvg", default=shutil.which("resvg") or "resvg")
    ap.add_argument("--baker", required=True, help="path to the atlas_baker executable")
    ap.add_argument("--out", default=os.path.join(ROOT, "assets", "baked"))
    args = ap.parse_args()

    os.makedirs(args.out, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        pngs = []
        for src in sorted(glob.glob(os.path.join(ROOT, "assets", "src", "sprites", "*.svg"))):
            name = os.path.splitext(os.path.basename(src))[0]
            dst = os.path.join(tmp, name + ".png")
            render(args.resvg, src, dst, SCALE)
            pngs.append(dst)
        subprocess.run([args.baker, os.path.join(args.out, "atlas.png"), os.path.join(args.out, "atlas.txt"),
                        str(SCALE), *pngs], check=True)
    for src in sorted(glob.glob(os.path.join(ROOT, "assets", "src", "backgrounds", "*.svg"))):
        name = os.path.splitext(os.path.basename(src))[0]
        render(args.resvg, src, os.path.join(args.out, name + ".png"), SCALE)
    print("baked assets into", args.out)


if __name__ == "__main__":
    sys.exit(main())
