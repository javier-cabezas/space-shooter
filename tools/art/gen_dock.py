#!/usr/bin/env python3
"""In-flight orbital docking beacon sprites in the locked round 2 style: painted hard-surface
brushed metal lit from the upper left, industrial hazard chevrons, recessed docking bay, and
glowing beacon emitters.

Exports two 84 x 84 design-unit sprites (baked at 2x into the atlas):
  - dock_beacon      : standard mid-run trader / hangar docking pad (teal-cyan emitters)
  - dock_beacon_boss : post-boss trader / extraction docking pad (emerald-gold emitters)
"""

import math
import os

SIZE = 84
CX = SIZE / 2.0
CY = SIZE / 2.0

STEEL = ((180, 186, 198), (110, 118, 132), (46, 52, 64))
DARK_METAL = ((86, 94, 108), (52, 58, 70), (24, 28, 36))
AMBER = (242, 182, 68)


def hexc(c, k=1.0):
    return "#%02x%02x%02x" % tuple(max(0, min(255, round(v * k))) for v in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def octagon_path(cx, cy, r, rot_deg=22.5):
    pts = []
    for i in range(8):
        a = math.radians(rot_deg + i * 45.0)
        pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
    return "M " + " L ".join("%.2f %.2f" % p for p in pts) + " Z"


def dock_svg(prefix, accent, secondary):
    light, mid, dark = STEEL
    dl, dm, dd = DARK_METAL
    acc_hi = mix(accent, (255, 255, 255), 0.45)
    sec_hi = mix(secondary, (255, 255, 255), 0.35)

    defs = [
        '<linearGradient id="%sm" x1="0" y1="0" x2="1" y2="1">'
        '<stop offset="0" stop-color="%s"/><stop offset="0.48" stop-color="%s"/>'
        '<stop offset="1" stop-color="%s"/></linearGradient>'
        % (prefix, hexc(light), hexc(mid), hexc(dark)),

        '<linearGradient id="%sdm" x1="0" y1="0" x2="1" y2="1">'
        '<stop offset="0" stop-color="%s"/><stop offset="0.5" stop-color="%s"/>'
        '<stop offset="1" stop-color="%s"/></linearGradient>'
        % (prefix, hexc(dl), hexc(dm), hexc(dd)),

        '<radialGradient id="%sbay" cx="0.38" cy="0.35" r="0.72">'
        '<stop offset="0" stop-color="#1d2c38"/><stop offset="0.65" stop-color="#0f1822"/>'
        '<stop offset="1" stop-color="#070c12"/></radialGradient>' % prefix,

        '<radialGradient id="%sglow">'
        '<stop offset="0" stop-color="#ffffff" stop-opacity="0.95"/>'
        '<stop offset="0.3" stop-color="%s" stop-opacity="0.75"/>'
        '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>'
        % (prefix, hexc(accent), hexc(accent)),

        '<radialGradient id="%ssglow">'
        '<stop offset="0" stop-color="#ffffff" stop-opacity="0.95"/>'
        '<stop offset="0.32" stop-color="%s" stop-opacity="0.7"/>'
        '<stop offset="1" stop-color="%s" stop-opacity="0"/></radialGradient>'
        % (prefix, hexc(secondary), hexc(secondary)),

        '<filter id="%ssh" x="-25%%" y="-25%%" width="150%%" height="150%%">'
        '<feGaussianBlur stdDeviation="1.4"/></filter>' % prefix,
    ]

    body = []
    add = body.append

    # Soft ambient shadow under the station buoy.
    outer_oct = octagon_path(CX, CY, 31.0)
    add('<path d="%s" transform="translate(1.8 2.2)" fill="#000" opacity="0.55" filter="url(#%ssh)"/>'
        % (outer_oct, prefix))

    # Four cardinal beacon pylons extending from the docking ring (N, E, S, W).
    for deg in (0, 90, 180, 270):
        add('<g transform="rotate(%d %.1f %.1f)">' % (deg, CX, CY))
        # Pylon fin
        add('<path d="M %.2f %.2f L %.2f %.2f L %.2f %.2f L %.2f %.2f Z" '
            'fill="url(#%sdm)" stroke="%s" stroke-width="0.7"/>'
            % (CX - 4.2, CY - 28.5, CX - 2.6, CY - 36.2, CX + 2.6, CY - 36.2, CX + 4.2, CY - 28.5,
               prefix, hexc(dd, 0.7)))
        # Lit highlight strip on the pylon
        add('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" stroke="#ffffff" stroke-opacity="0.28" stroke-width="0.6"/>'
            % (CX - 3.3, CY - 29.2, CX - 2.1, CY - 35.4))
        # Emitter bulb at pylon tip
        tip_y = CY - 36.2
        add('<circle cx="%.2f" cy="%.2f" r="6.0" fill="url(#%ssglow)" opacity="0.85" style="mix-blend-mode:screen"/>'
            % (CX, tip_y, prefix))
        add('<circle cx="%.2f" cy="%.2f" r="2.0" fill="%s"/>' % (CX, tip_y, hexc(secondary)))
        add('<circle cx="%.2f" cy="%.2f" r="1.0" fill="%s"/>' % (CX, tip_y, hexc(sec_hi)))
        add('</g>')

    # Main bevelled octagonal hull ring.
    add('<path d="%s" fill="url(#%sm)" stroke="%s" stroke-width="0.9"/>'
        % (outer_oct, prefix, hexc(dark, 0.7)))
    # Top-left bright specular rim on outer hull.
    add('<path d="%s" fill="none" stroke="#ffffff" stroke-opacity="0.34" stroke-width="0.7" '
        'transform="translate(-0.35 -0.35)"/>' % outer_oct)

    # Secondary stepped armour collar.
    mid_oct = octagon_path(CX, CY, 26.2)
    add('<path d="%s" fill="url(#%sdm)" stroke="#000" stroke-opacity="0.55" stroke-width="0.8"/>'
        % (mid_oct, prefix))

    # Four diagonal heavy docking clamp blocks (NW, NE, SE, SW) with rivets.
    for deg in (45, 135, 225, 315):
        add('<g transform="rotate(%d %.1f %.1f)">' % (deg, CX, CY))
        add('<rect x="%.2f" y="%.2f" width="11.0" height="6.8" rx="1.2" '
            'fill="url(#%sm)" stroke="%s" stroke-width="0.7"/>'
            % (CX - 5.5, CY - 32.0, prefix, hexc(dark, 0.75)))
        add('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" stroke="#ffffff" stroke-opacity="0.35" stroke-width="0.6"/>'
            % (CX - 4.7, CY - 31.2, CX + 4.7, CY - 31.2))
        # Clamp accent bar
        add('<rect x="%.2f" y="%.2f" width="5.4" height="1.8" rx="0.6" fill="%s"/>'
            % (CX - 2.7, CY - 27.6, hexc(accent)))
        # Corner rivets
        for rx in (CX - 3.6, CX + 3.6):
            add('<circle cx="%.2f" cy="%.2f" r="0.85" fill="%s"/>' % (rx, CY - 29.6, hexc(dark)))
            add('<circle cx="%.2f" cy="%.2f" r="0.35" fill="#ffffff" opacity="0.55"/>' % (rx - 0.25, CY - 29.85))
        add('</g>')

    # Recessed octagonal landing bay interior.
    inner_oct = octagon_path(CX, CY, 21.8)
    add('<path d="%s" fill="url(#%sbay)" stroke="#000" stroke-opacity="0.7" stroke-width="1.0"/>'
        % (inner_oct, prefix))
    # Subtle deck panel grid inside the bay (clipped to inner octagon).
    add('<defs><clipPath id="%sclip"><path d="%s"/></clipPath></defs>' % (prefix, inner_oct))
    add('<g clip-path="url(#%sclip)">' % prefix)
    for offset in (-12, -6, 0, 6, 12):
        add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-opacity="0.12" stroke-width="0.6"/>'
            % (CX - 22, CY + offset, CX + 22, CY + offset, hexc(accent)))
        add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-opacity="0.12" stroke-width="0.6"/>'
            % (CX + offset, CY - 22, CX + offset, CY + 22, hexc(accent)))
    # Top and bottom industrial hazard chevron strips framing the bay entry.
    for sy in (CY - 19.6, CY + 16.4):
        add('<rect x="%.1f" y="%.1f" width="24" height="3.2" fill="#181c22"/>' % (CX - 12, sy))
        for hx in range(-12, 13, 5):
            add('<path d="M %.1f %.1f L %.1f %.1f L %.1f %.1f L %.1f %.1f Z" fill="%s" opacity="0.85"/>'
                % (CX + hx, sy + 3.2, CX + hx + 2.4, sy, CX + hx + 4.4, sy, CX + hx + 2.0, sy + 3.2,
                   hexc(secondary)))
    add('</g>')

    # Glowing inner docking ring rail & corner landing brackets.
    rail_oct = octagon_path(CX, CY, 19.8)
    add('<path d="%s" fill="none" stroke="%s" stroke-opacity="0.55" stroke-width="1.1"/>'
        % (rail_oct, hexc(accent)))

    # Central glowing docking pad reticle + dual approach chevrons.
    add('<circle cx="%.1f" cy="%.1f" r="14.5" fill="url(#%sglow)" opacity="0.32" style="mix-blend-mode:screen"/>'
        % (CX, CY, prefix))
    # Metallic outer target circle
    add('<circle cx="%.1f" cy="%.1f" r="11.2" fill="none" stroke="%s" stroke-opacity="0.72" '
        'stroke-width="1.2" stroke-dasharray="5.5 3.3"/>' % (CX, CY, hexc(accent)))
    # Four inward docking corner brackets
    for sx in (-1, 1):
        for sy in (-1, 1):
            bx = CX + sx * 8.4
            by = CY + sy * 8.4
            add('<path d="M %.2f %.2f L %.2f %.2f L %.2f %.2f" fill="none" stroke="%s" '
                'stroke-width="1.5" stroke-linecap="square"/>'
                % (bx - sx * 3.8, by, bx, by, bx, by - sy * 3.8, hexc(acc_hi)))

    # Crisp central docking emblem (stylised landing pad chevron / anchor core).
    add('<circle cx="%.1f" cy="%.1f" r="4.6" fill="%s" fill-opacity="0.22" stroke="%s" stroke-width="1.1"/>'
        % (CX, CY, hexc(accent), hexc(acc_hi)))
    add('<circle cx="%.1f" cy="%.1f" r="1.9" fill="%s"/>' % (CX, CY, hexc(acc_hi)))
    # Top & bottom subtle directional guide chevrons inside the bay.
    for sy in (-1, 1):
        tip = CY + sy * 12.2
        base = CY + sy * 14.8
        add('<path d="M %.2f %.2f L %.2f %.2f L %.2f %.2f" fill="none" stroke="%s" '
            'stroke-width="1.3" stroke-linecap="round" stroke-linejoin="round" opacity="0.88"/>'
            % (CX - 4.0, base, CX, tip, CX + 4.0, base, hexc(sec_hi)))

    # Outer panel seam lines on the bevelled ring for hard-surface crispness.
    for deg in (22.5, 67.5, 112.5, 157.5, 202.5, 247.5, 292.5, 337.5):
        a = math.radians(deg)
        x1, y1 = CX + math.cos(a) * 26.2, CY + math.sin(a) * 26.2
        x2, y2 = CX + math.cos(a) * 30.8, CY + math.sin(a) * 30.8
        add('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" stroke="#000" stroke-opacity="0.45" stroke-width="0.6"/>'
            % (x1, y1, x2, y2))

    return (
        '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
        '<defs>%s</defs>%s</svg>'
        % (SIZE, SIZE, SIZE, SIZE, "".join(defs), "".join(body))
    )


def all_dock_sprites():
    return {
        "dock_beacon": dock_svg("db", accent=(76, 224, 212), secondary=AMBER),
        "dock_beacon_boss": dock_svg("dbb", accent=(112, 242, 162), secondary=(255, 206, 92)),
    }


if __name__ == "__main__":
    out_dir = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                            "..", "..", "assets", "src", "sprites"))
    os.makedirs(out_dir, exist_ok=True)
    for name, text in all_dock_sprites().items():
        with open(os.path.join(out_dir, name + ".svg"), "w", encoding="utf-8") as f:
            f.write(text)
        print("wrote", name + ".svg")
