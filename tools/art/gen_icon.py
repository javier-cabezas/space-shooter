#!/usr/bin/env python3
"""App icon in the locked round 2 style: the Lance interceptor launching out of
deep space inside a bevelled gunmetal rounded-square badge.

Built from the shared round 2 ship geometry and renderer (gen_round2.py) so any
change to the Lance hull carries over automatically.

    python3 tools/art/gen_icon.py            # writes the review sheet in docs/design/icon
    (export_game_art.py writes assets/src/icon.svg, and bake.py bakes PNG + ICO)
"""

import importlib.util
import os
import random
import re
import shutil
import struct
import subprocess
import sys

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("gen_round2", os.path.join(_here, "gen_round2.py"))
r2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(r2)

ROOT = os.path.normpath(os.path.join(_here, "..", ".."))
SIZE = 128
ICO_SIZES = (16, 24, 32, 48, 64, 128, 256)
RUNTIME_ICON_SIZES = (16, 32, 64, 256)


def icon_svg(size=SIZE):
    """Return the standalone app icon SVG at `size` x `size` (128x128 design units)."""
    svg = r2.Svg()
    fx = r2.common_defs(svg)

    # Outer badge shadow (subtle, stays inside the 128x128 viewBox).
    sh = svg.uid("bsh")
    svg.defs.append(
        '<filter id="%s" x="-15%%" y="-15%%" width="130%%" height="130%%">'
        '<feGaussianBlur stdDeviation="2.0"/></filter>' % sh
    )
    svg.add('<rect x="6" y="7" width="116" height="116" rx="26" fill="#000000" fill-opacity="0.55" filter="url(#%s)"/>' % sh)

    # Brushed gunmetal outer bezel, lit from the upper left (matching docs/art/STYLE.md).
    bez = svg.uid("bez")
    svg.defs.append(
        '<linearGradient id="%s" x1="0" y1="0" x2="1" y2="1">'
        '<stop offset="0" stop-color="#a2aec4"/>'
        '<stop offset="0.32" stop-color="#5d677c"/>'
        '<stop offset="0.72" stop-color="#2b3140"/>'
        '<stop offset="1" stop-color="#141822"/></linearGradient>' % bez
    )
    svg.add('<rect x="5" y="5" width="118" height="118" rx="26" fill="url(#%s)" stroke="#080a10" stroke-width="1.2"/>' % bez)

    # Subtle upper-left specular rim on the outer bezel.
    rim = svg.uid("rim")
    svg.defs.append(
        '<linearGradient id="%s" x1="0" y1="0" x2="1" y2="1">'
        '<stop offset="0" stop-color="#eef5ff" stop-opacity="0.55"/>'
        '<stop offset="0.45" stop-color="#ffffff" stop-opacity="0"/>'
        '<stop offset="0.8" stop-color="#6cb4ff" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#6cb4ff" stop-opacity="0.28"/></linearGradient>' % rim
    )
    svg.add('<rect x="6.2" y="6.2" width="115.6" height="115.6" rx="24.8" fill="none" stroke="url(#%s)" stroke-width="1.2"/>' % rim)

    # Inner deep-space viewport clip.
    inner_clip = svg.uid("icp")
    svg.defs.append('<clipPath id="%s"><rect x="10" y="10" width="108" height="108" rx="21"/></clipPath>' % inner_clip)

    # Deep space backdrop (#020308 darkest tone, diagonal nebula colour, soft backlight behind ship).
    bg = svg.uid("sbg")
    svg.defs.append(
        '<linearGradient id="%s" x1="0" y1="0" x2="0.4" y2="1">'
        '<stop offset="0" stop-color="#070a18"/>'
        '<stop offset="0.55" stop-color="#04050e"/>'
        '<stop offset="1" stop-color="#020308"/></linearGradient>' % bg
    )
    neb_p = svg.uid("nbp")
    svg.defs.append(
        '<radialGradient id="%s" cx="0.24" cy="0.26" r="0.72">'
        '<stop offset="0" stop-color="#6a3a98" stop-opacity="0.55"/>'
        '<stop offset="0.55" stop-color="#381c62" stop-opacity="0.22"/>'
        '<stop offset="1" stop-color="#020308" stop-opacity="0"/></radialGradient>' % neb_p
    )
    neb_t = svg.uid("nbt")
    svg.defs.append(
        '<radialGradient id="%s" cx="0.8" cy="0.78" r="0.65">'
        '<stop offset="0" stop-color="#1c6890" stop-opacity="0.45"/>'
        '<stop offset="0.55" stop-color="#0d3552" stop-opacity="0.18"/>'
        '<stop offset="1" stop-color="#020308" stop-opacity="0"/></radialGradient>' % neb_t
    )
    neb_w = svg.uid("nbw")
    svg.defs.append(
        '<radialGradient id="%s" cx="0.5" cy="0.52" r="0.44">'
        '<stop offset="0" stop-color="#2ca8ff" stop-opacity="0.34"/>'
        '<stop offset="0.5" stop-color="#1b5ea8" stop-opacity="0.14"/>'
        '<stop offset="1" stop-color="#020308" stop-opacity="0"/></radialGradient>' % neb_w
    )
    thruster_glow = svg.uid("tgl")
    svg.defs.append(
        '<radialGradient id="%s" cx="0.5" cy="0.5" r="0.5">'
        '<stop offset="0" stop-color="#ffaa48" stop-opacity="0.52"/>'
        '<stop offset="0.45" stop-color="#ff7828" stop-opacity="0.22"/>'
        '<stop offset="1" stop-color="#ff5010" stop-opacity="0"/></radialGradient>' % thruster_glow
    )

    inner = []
    inner.append('<rect x="10" y="10" width="108" height="108" fill="url(#%s)"/>' % bg)
    inner.append('<rect x="10" y="10" width="108" height="108" fill="url(#%s)"/>' % neb_p)
    inner.append('<rect x="10" y="10" width="108" height="108" fill="url(#%s)"/>' % neb_t)
    inner.append('<rect x="10" y="10" width="108" height="108" fill="url(#%s)"/>' % neb_w)

    # Crisp deterministic stars (kept away from the centre so they frame the hull cleanly).
    rng = random.Random(4207)
    stars = [
        (22, 24, 1.35, 0.95, True),
        (104, 29, 1.25, 0.9, True),
        (26, 98, 1.15, 0.85, False),
        (102, 92, 1.3, 0.9, True),
        (36, 18, 0.8, 0.7, False),
        (92, 20, 0.85, 0.75, False),
        (18, 52, 0.9, 0.75, False),
        (110, 56, 0.85, 0.7, False),
        (19, 78, 0.75, 0.65, False),
        (109, 76, 0.75, 0.6, False),
        (46, 108, 0.8, 0.65, False),
        (86, 106, 0.85, 0.7, False),
        (30, 38, 0.65, 0.55, False),
        (97, 42, 0.7, 0.6, False),
    ]
    for sx, sy, sr, sa, spike in stars:
        col = r2.hexc(rng.choice(r2.STAR_COLOURS))
        inner.append('<circle cx="%.1f" cy="%.1f" r="%.2f" fill="%s" fill-opacity="%.2f"/>' % (sx, sy, sr, col, sa))
        if spike:
            ln = sr * 3.8
            inner.append(
                '<g stroke="%s" stroke-opacity="%.2f" stroke-width="0.6" stroke-linecap="round">'
                '<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f"/>'
                '<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f"/></g>'
                '<circle cx="%.1f" cy="%.1f" r="%.2f" fill="%s" fill-opacity="0.2"/>'
                % (col, sa * 0.65, sx - ln, sy, sx + ln, sy, sx, sy - ln, sx, sy + ln, sx, sy, sr * 2.6, col)
            )

    # Twin cobalt-blue laser bolts firing up from the wingtip cannons.
    # Wing cannons sit at x = 8 and x = 36 in Lance sprite coords (centre x = 22).
    k = 1.62
    cx, cy = 64.0, 56.0
    sp = r2.SPRITES["player_lance"]
    left_gun_x = cx + (8.0 - sp["w"] / 2.0) * k
    right_gun_x = cx + (36.0 - sp["w"] / 2.0) * k
    bolt_grad = svg.uid("blt")
    svg.defs.append(
        '<linearGradient id="%s" x1="0" y1="0" x2="0" y2="1">'
        '<stop offset="0" stop-color="#ffffff"/>'
        '<stop offset="0.35" stop-color="#6ed4ff"/>'
        '<stop offset="1" stop-color="#1e96dc" stop-opacity="0"/></linearGradient>' % bolt_grad
    )
    for gx in (left_gun_x, right_gun_x):
        inner.append('<ellipse cx="%.2f" cy="24" rx="4.2" ry="11.5" fill="#2cb4ff" fill-opacity="0.32" filter="url(#%s)"/>'
                     % (gx, fx["soft"]))
        inner.append('<rect x="%.2f" y="14" width="3.0" height="21" rx="1.5" fill="url(#%s)"/>'
                     % (gx - 1.5, bolt_grad))
        inner.append('<ellipse cx="%.2f" cy="19" rx="1.1" ry="5.0" fill="#ffffff" fill-opacity="0.92"/>' % gx)

    # Warm ambient engine glow underneath the tail.
    inner.append('<ellipse cx="64" cy="99" rx="28" ry="19" fill="url(#%s)"/>' % thruster_glow)

    # Twin afterburner plumes centred on the Lance's twin nozzles (x = 19, 25; y = 49 in sprite coords).
    # r2.fx_flame draws its symmetry axis at x - 3.2 * flame_k, so offset by +3.2 * flame_k.
    flame_k = 1.12
    for nx in (19.0, 25.0):
        ex = cx + (nx - sp["w"] / 2.0) * k
        ey = cy + (48.0 - sp["h"] / 2.0) * k
        inner.append(r2.fx_flame(svg, ex + 3.2 * flame_k, ey, k=flame_k, col=(255, 148, 48)))

    # Soft drop shadow behind the ship so the silhouette lifts off the space backdrop.
    ship_shadow = svg.uid("ssh")
    svg.defs.append(
        '<filter id="%s" x="-30%%" y="-30%%" width="160%%" height="160%%">'
        '<feGaussianBlur stdDeviation="2.4"/></filter>' % ship_shadow
    )
    hull_pts = " ".join("%g,%g" % p for p in sp["parts"][0][1])
    inner.append(
        '<g transform="translate(%g %g) scale(%g) translate(%g %g)" filter="url(#%s)" opacity="0.7">'
        '<polygon points="%s" fill="#000000"/></g>'
        % (cx + 2.5, cy + 3.5, k, -sp["w"] / 2.0, -sp["h"] / 2.0, ship_shadow, hull_pts)
    )

    # The Lance interceptor itself, rendered with the exact round-2 hard-surface pipeline.
    inner.append(r2.place(r2.real_sprite(svg, "player_lance", fx), "player_lance", cx, cy, k=k))

    # Subtle inner vignette / recessed bevel so the space window sits cleanly inside the metal bezel.
    vig = svg.uid("vig")
    svg.defs.append(
        '<radialGradient id="%s" cx="0.5" cy="0.5" r="0.68">'
        '<stop offset="0.72" stop-color="#000000" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#000000" stop-opacity="0.5"/></radialGradient>' % vig
    )
    inner.append('<rect x="10" y="10" width="108" height="108" fill="url(#%s)"/>' % vig)

    svg.add('<g clip-path="url(#%s)">%s</g>' % (inner_clip, "".join(inner)))

    # Crisp dark inner seam around the recessed viewport.
    svg.add('<rect x="10" y="10" width="108" height="108" rx="21" fill="none" stroke="#06080f" stroke-width="1.4"/>')

    return (
        '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
        '<defs>%s</defs>%s</svg>'
        % (size, size, SIZE, SIZE, "".join(svg.defs), "".join(svg.body))
    )


def write_ico(png_entries, dst_path):
    """Pack [(size, png_bytes), ...] into a multi-resolution Windows .ico file.

    Uses PNG-encoded entries (supported by Windows Vista+, rc.exe and llvm-rc)
    with explicit width, height, planes=1 and bit_count=32 in the directory.
    """
    entries = sorted(png_entries, key=lambda item: item[0])
    header = struct.pack("<HHH", 0, 1, len(entries))
    offset = 6 + 16 * len(entries)
    directory = []
    payloads = []
    for dim, data in entries:
        if not (1 <= dim <= 256):
            raise ValueError("ICO icon dimension out of range: %d" % dim)
        if not data.startswith(b"\x89PNG\r\n\x1a\n"):
            raise ValueError("ICO entry for %dpx is not a PNG" % dim)
        bdim = 0 if dim == 256 else dim
        directory.append(struct.pack("<BBBBHHII", bdim, bdim, 0, 0, 1, 32, len(data), offset))
        payloads.append(data)
        offset += len(data)
    with open(dst_path, "wb") as f:
        f.write(header)
        for entry in directory:
            f.write(entry)
        for data in payloads:
            f.write(data)


def sheet():
    """A review sheet showing the app icon across OS sizes on dark and light backgrounds."""
    raw = icon_svg(SIZE)
    body = raw.split(">", 1)[1].rsplit("</svg>", 1)[0]
    bare = re.sub(r"<defs>.*?</defs>", "", body, flags=re.S)

    w, h = 780, 424
    parts = [
        '<rect width="%d" height="%d" fill="#0b0d14"/>' % (w, h),
        '<text x="24" y="38" font-family="DejaVu Sans Mono, monospace" font-size="20" fill="#e8dcc8">'
        'Space Shooter app icon (256, 128, 64, 48, 32, 16 px)</text>',
        # Left hero tile (256px)
        '<rect x="24" y="58" width="292" height="340" rx="10" fill="#141826" stroke="#3a3f52"/>',
        '<g transform="translate(42 84) scale(2)">%s</g>' % body,
        '<text x="42" y="380" font-family="DejaVu Sans Mono, monospace" font-size="13" fill="#b8b0a0">256 px (dark)</text>',
        # Right dark strip
        '<rect x="332" y="58" width="424" height="164" rx="10" fill="#141826" stroke="#3a3f52"/>',
        # Right light strip
        '<rect x="332" y="234" width="424" height="164" rx="10" fill="#e4e8f0" stroke="#9aa4b4"/>',
    ]
    for row_y, label_col in ((58, "#b8b0a0"), (234, "#2c3342")):
        x = 352
        for dim in (128, 64, 48, 32, 16):
            scale = dim / float(SIZE)
            y = row_y + 10 + (128 - dim) // 2
            parts.append('<g transform="translate(%d %d) scale(%g)">%s</g>' % (x, y, scale, bare))
            parts.append(
                '<text x="%d" y="%d" text-anchor="middle" font-family="DejaVu Sans Mono, monospace" '
                'font-size="11" fill="%s">%d</text>' % (x + dim // 2, row_y + 154, label_col, dim)
            )
            x += dim + 22
    return '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d">%s</svg>' % (w, h, "".join(parts))


def main():
    out_dir = os.path.join(ROOT, "docs", "design", "icon")
    os.makedirs(out_dir, exist_ok=True)
    svg_path = os.path.join(out_dir, "app_icon.svg")
    with open(svg_path, "w", encoding="utf-8") as f:
        f.write(sheet())
    resvg = shutil.which("resvg") or (sys.argv[1] if len(sys.argv) > 1 else None)
    if resvg:
        subprocess.run([resvg, svg_path, os.path.join(out_dir, "app_icon.png")], check=True)
    print("wrote", os.path.relpath(out_dir, os.getcwd()))


if __name__ == "__main__":
    main()
