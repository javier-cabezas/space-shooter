#!/usr/bin/env python3
"""Bake assets/src/**/*.svg into the files the game loads (assets/baked/).

  * sprites/*.svg      -> rendered at SCALE x with resvg, then packed into
                          atlas.png + atlas.txt by the atlas_baker tool
  * portraits/*.png    -> packed into the same atlas as they are: 3D renders of
                          200 x 240 units, already at SCALE x
  * backgrounds/*.svg  -> rendered at SCALE x as standalone PNGs
  * icon.svg           -> rendered at standard OS sizes into icon.png (256 px),
                          smaller runtime PNGs (16, 32, 64 px) and icon.ico

Usage:
    python3 tools/art/bake.py --resvg /path/to/resvg --baker build/.../atlas_baker

The baked output is committed, so a normal game build needs neither Python nor
resvg. Re-run this after changing any art source.
"""

import argparse
import glob
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile

_here = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(_here, "..", ".."))
SCALE = 2


def _load_gen_icon():
    spec = importlib.util.spec_from_file_location("gen_icon", os.path.join(_here, "gen_icon.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def render(resvg, src, dst, scale):
    subprocess.run([resvg, "--zoom", str(scale), src, dst], check=True)


def render_size(resvg, src, dst, size):
    subprocess.run([resvg, "--width", str(size), "--height", str(size), src, dst], check=True)


def bake_icon(resvg, out_dir):
    src = os.path.join(ROOT, "assets", "src", "icon.svg")
    if not os.path.exists(src):
        return
    gi = _load_gen_icon()
    with tempfile.TemporaryDirectory() as tmp:
        ico_entries = []
        for dim in gi.ICO_SIZES:
            dst = os.path.join(tmp, "icon_%d.png" % dim)
            render_size(resvg, src, dst, dim)
            with open(dst, "rb") as f:
                data = f.read()
            ico_entries.append((dim, data))
            if dim == 256:
                shutil.copyfile(dst, os.path.join(out_dir, "icon.png"))
            elif dim in gi.RUNTIME_ICON_SIZES:
                shutil.copyfile(dst, os.path.join(out_dir, "icon_%d.png" % dim))
        gi.write_ico(ico_entries, os.path.join(out_dir, "icon.ico"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--resvg", default=shutil.which("resvg") or "resvg")
    ap.add_argument("--baker", help="path to the atlas_baker executable")
    ap.add_argument("--out", default=os.path.join(ROOT, "assets", "baked"))
    ap.add_argument("--only-icon", action="store_true", help="only bake assets/src/icon.svg")
    args = ap.parse_args()

    os.makedirs(args.out, exist_ok=True)
    if not args.only_icon:
        if not args.baker:
            ap.error("--baker is required unless --only-icon is passed")
        with tempfile.TemporaryDirectory() as tmp:
            pngs = []
            for src in sorted(glob.glob(os.path.join(ROOT, "assets", "src", "sprites", "*.svg"))):
                name = os.path.splitext(os.path.basename(src))[0]
                dst = os.path.join(tmp, name + ".png")
                render(args.resvg, src, dst, SCALE)
                pngs.append(dst)
            pngs += sorted(glob.glob(os.path.join(ROOT, "assets", "src", "portraits", "*.png")))
            subprocess.run([args.baker, os.path.join(args.out, "atlas.png"), os.path.join(args.out, "atlas.txt"),
                            str(SCALE), *pngs], check=True)
        for src in sorted(glob.glob(os.path.join(ROOT, "assets", "src", "backgrounds", "*.svg"))):
            name = os.path.splitext(os.path.basename(src))[0]
            render(args.resvg, src, os.path.join(args.out, name + ".png"), SCALE)
    bake_icon(args.resvg, args.out)
    print("baked assets into", args.out)


if __name__ == "__main__":
    sys.exit(main())
