"""Shots, flashes, rings, smoke and beams, painted from formulas and packed into one picture.

The player's shots are long and point where they fly, and are drawn as added light. The enemies' are round,
with a dark rim that keeps them apart from a bright explosion or planet behind them, and are drawn over all
else. What has no colour here (white or grey) is tinted by the game.
"""

import os

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

SCALE = 4  # pixels in a game unit
GAP = 3    # pixels between two pictures


def grid(w, h):
    """x to the right and y down, in game units from the middle of a picture of w x h of them."""
    y, x = np.mgrid[0:round(h * SCALE), 0:round(w * SCALE)]
    return (x + 0.5) / SCALE - w / 2, (y + 0.5) / SCALE - h / 2


def ramp(v, a, b):
    """0 at `a`, 1 at `b` and smooth in between."""
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def layers(shape, *parts):
    """Lays (colour, strength) over each other as light, and gives back straight RGBA."""
    rgb = np.zeros((*shape, 3))
    for colour, strength in parts:
        rgb = rgb + np.asarray(colour) * np.clip(strength, 0, 1)[..., None]
    cover = np.clip(rgb.max(-1), 0, 1)
    peak = np.maximum(rgb.max(-1), 1e-4)[..., None]
    white = np.clip(rgb - 1.0, 0, None).sum(-1, keepdims=True) * 0.5  # too bright goes white
    return np.dstack([np.clip(rgb / peak + white, 0, 1), cover])


def white(cover):
    return np.dstack([np.ones((*cover.shape, 3)), np.clip(cover, 0, 1)])


def spindle(y, top, length, widest, nose, tail):
    """Half the width of something long at `y`: from a point at `top` to 1 at `widest` of its length and back to 0."""
    t = np.clip((y - top) / length, 0, 1)
    return np.where(t < widest, (t / widest) ** nose, ((1 - t) / (1 - widest)) ** tail)


def laser():
    """The Lance's: a cobalt needle."""
    x, y = grid(10, 38)
    w = np.maximum(spindle(y, -17, 34, 0.24, 0.6, 0.8), 0.02)
    return layers(x.shape, ((0.10, 0.36, 1.0), 0.85 * np.exp(-((x / (2.9 * w)) ** 2)) * w**0.4),
                  ((0.55, 0.80, 1.0), np.exp(-((x / (1.5 * w)) ** 2)) * w**0.5), ((1, 1, 1), 1.2 * np.exp(-((x / (0.8 * w)) ** 2)) * ramp(w, 0.1, 0.7)))


def flak():
    """The Aegis's: a blunt glowing slug that sheds fire."""
    x, y = grid(14, 28)
    head = np.hypot(x, (y + 6.0) * np.where(y < -6, 1.15, 0.62))
    w = np.maximum(spindle(y, -11, 24, 0.22, 0.5, 1.1), 0.02)
    ragged = 1.0 + 0.18 * np.sin(y * 2.1 + x * 0.9) * ramp(y, -4, 6)
    return layers(x.shape, ((1.0, 0.34, 0.03), 0.8 * np.exp(-((x / (4.4 * w * ragged)) ** 2)) * w**0.7),
                  ((1.0, 0.62, 0.12), np.exp(-((head / 3.4) ** 4))), ((1, 1, 0.9), 1.2 * np.exp(-((head / 2.0) ** 3))))


def bolt():
    """The Wisp's: a violet arrowhead with swept wings."""
    x, y = grid(16, 26)
    a = np.abs(x)
    w = np.maximum(spindle(y, -11, 21, 0.38, 0.9, 1.3), 0.02)
    wing = np.exp(-(((y + 4.5 - 1.55 * a) / 1.5) ** 2)) * ramp(a, 6.4, 3.0)
    return layers(x.shape, ((0.50, 0.16, 1.0), 0.75 * np.exp(-((x / (3.6 * w)) ** 2)) * w**0.5), ((0.70, 0.36, 1.0), 0.95 * wing),
                  ((1, 0.94, 1), 1.2 * np.exp(-((x / (1.35 * w)) ** 2)) * ramp(w, 0.1, 0.8)))


def orb(size, r, rim, rgb, hot, swirl=0.0):
    """An enemy's: a round body with a white-hot middle in a dark rim, `r` units to the edge of its colour."""
    x, y = grid(size, size)
    d = np.hypot(x, y) / r
    if swirl:
        d = d * (1.0 + swirl * np.sin(3.0 * np.arctan2(y, x) + 5.0 * d) * ramp(d, 0.1, 0.8) * ramp(d, 1.3, 0.8))
    body = ramp(d, 1.08, 0.92)
    dark = np.array(rgb) * 0.10
    colour = dark + (np.array(rgb) - dark) * body[..., None]
    colour = colour + (np.array(hot) - colour) * (ramp(d, 0.86, 0.50) * 0.9)[..., None]
    colour = colour + (1.0 - colour) * ramp(d, 0.58, 0.24)[..., None]
    return np.dstack([colour, np.maximum(body, 0.80 * ramp(d, 1.0 + rim, 1.0 + rim * 0.25))])


def glow():
    x, y = grid(24, 24)
    d = np.hypot(x, y) / 12
    return white((np.exp(-4.2 * d * d) - np.exp(-4.2)) / (1 - np.exp(-4.2)))


def streak():
    """A spark, or a piece of a trail: brightest at the top."""
    x, y = grid(6, 24)
    w = np.maximum(spindle(y, -11.5, 23, 0.12, 0.5, 0.9), 0.02)
    return white(np.exp(-((x / (1.5 * w)) ** 2)) * w**0.8)


def flash():
    """Out of a muzzle, which is at the bottom of the picture: a tongue forward and one to either side."""
    x, y = grid(28, 32)
    up = 15.0 - y
    tongue = np.exp(-((x / (0.8 + 3.4 * spindle(-up, -29, 29, 0.62, 0.8, 0.5))) ** 2)) * ramp(up, 29, 8) * ramp(up, -0.5, 1.5)
    side = 0.0
    for s in (-1, 1):
        along, across = s * x * 0.80 + up * 0.60, -s * x * 0.60 + up * 0.80
        side = side + np.exp(-((across - 0.8) / (0.4 + 1.3 * ramp(along, 14, 1))) ** 2) * ramp(along, 14, 2) * ramp(along, -1, 1)
    return white(tongue + 0.8 * side + 0.9 * np.exp(-((x**2 + (up - 2.0) ** 2) / 10.0)))


def star(seed, spikes):
    """A hit: uneven spikes round a bright middle."""
    x, y = grid(40, 40)
    d, a = np.hypot(x, y), np.arctan2(y, x)
    rng = np.random.default_rng(seed)
    total = np.exp(-((d / 3.6) ** 2)) * 1.2
    for i in range(spikes):
        at = 2 * np.pi * (i + rng.uniform(-0.32, 0.32)) / spikes
        length = rng.uniform(8, 19)
        off = np.angle(np.exp(1j * (a - at)))
        total = total + np.exp(-((off * d / (0.25 + 1.0 * ramp(d, length, 0))) ** 2)) * ramp(d, length, length * 0.15) * (np.abs(off) < 1.2)
    return white(total)


def ring():
    """A shock wave: a sharp front with a faint wash behind it."""
    x, y = grid(68, 68)
    d, a = np.hypot(x, y) / 32, np.arctan2(y, x)
    uneven = 1.0 + 0.16 * np.sin(5 * a + 1) + 0.12 * np.sin(11 * a + 2)
    front = np.where(d > 0.94, np.exp(-(((d - 0.94) / 0.020) ** 2)), np.exp(-(((0.94 - d) / 0.055) ** 1.2)))
    return white(front * uneven * 0.85 + 0.16 * ramp(d, 0.35, 0.94) * (d < 0.94))


def puff(seed):
    """A small ball of smoke, lit from the upper left."""
    rng = np.random.default_rng(seed)
    x, y = grid(32, 32)
    bulk = np.zeros_like(x)
    for i in range(16):
        a, far = rng.uniform(0, 2 * np.pi), 7.5 * np.sqrt(rng.uniform(0, 1))
        r = rng.uniform(3.2, 6.0)
        inside = r * r - (x - far * np.cos(a)) ** 2 - (y - far * np.sin(a)) ** 2
        bulk = np.maximum(bulk, np.where(inside > 0, np.sqrt(np.maximum(inside, 0)) + (r - 3) * 0.3, 0))
    n = gaussian_filter(rng.standard_normal(x.shape), 1.2 * SCALE)
    fine = gaussian_filter(rng.standard_normal(x.shape), 0.5 * SCALE)
    n += 0.5 * n.std() * fine / fine.std()
    bulk = gaussian_filter(np.clip(bulk + 0.6 * n / n.std() * (bulk > 0), 0, None), 0.6 * SCALE)
    dy, dx = np.gradient(bulk, 1 / SCALE)
    shade = np.clip(0.62 + 0.30 * (dx * 0.75 + dy * 0.65) / np.sqrt(1 + dx * dx + dy * dy) * 1.5, 0.22, 1.0)
    cover = (1 - np.exp(-bulk * 0.42)) * ramp(np.hypot(x, y), 15.8, 11)
    return np.dstack([np.repeat(shade[..., None], 3, 2), cover])


def beam_core():
    x, _ = grid(16, 8)
    return white(np.exp(-((np.abs(x) / 3.2) ** 2.2)))


def beam_cap():
    """The round end of a beam, behind where it starts: beam_core's last row, fading downwards."""
    x, y = grid(16, 8)
    return white(np.exp(-((np.hypot(x, y + 4.0) / 3.2) ** 2.2)))


def beam_wisps():
    """Threads of plasma winding along a beam. It repeats from top to bottom."""
    h = 64
    x, y = grid(28, h)
    rng = np.random.default_rng(8)
    total = np.zeros_like(x)
    for i in range(7):
        turns, phase, side = rng.integers(1, 4), rng.uniform(0, 2 * np.pi), rng.uniform(3.0, 9.0)
        kink = 1.4 * np.sin(2 * np.pi * rng.integers(4, 9) * y / h + rng.uniform(0, 6))
        at = side * np.sin(2 * np.pi * turns * y / h + phase) + kink
        bright = 0.55 + 0.45 * np.sin(2 * np.pi * rng.integers(1, 4) * y / h + rng.uniform(0, 6))
        total += bright * (np.exp(-(((x - at) / 0.42) ** 2)) + 0.28 * np.exp(-(((x - at) / 1.5) ** 2)))
    return white(total * ramp(np.abs(x), 13.8, 9))


SPRITES = {
    "laser": laser, "flak": flak, "bolt": bolt,
    "orb": lambda: orb(18, 5.4, 0.45, (1.0, 0.10, 0.46), (1.0, 0.50, 0.76)),
    "orb_big": lambda: orb(28, 8.2, 0.38, (0.96, 0.13, 0.03), (1.0, 0.56, 0.16), swirl=0.08),
    "shell": lambda: orb(28, 8.0, 0.40, (0.98, 0.60, 0.06), (1.0, 0.86, 0.42), swirl=0.06),
    "glow": glow, "streak": streak, "flash": flash, "star_0": lambda: star(2, 9), "star_1": lambda: star(7, 11), "ring": ring,
    "puff_0": lambda: puff(1), "puff_1": lambda: puff(2), "puff_2": lambda: puff(3),
    "beam_core": beam_core, "beam_cap": beam_cap, "beam_wisps": beam_wisps,
}
REPEATS = {"beam_core", "beam_wisps"}  # from top to bottom: the rows beyond the picture carry on, so no seam shows


def write_atlas(out):
    width, x, y, row = 512, GAP, GAP, 0
    made = sorted(((name, np.round(make() * 255).astype(np.uint8)) for name, make in SPRITES.items()), key=lambda p: -p[1].shape[0])
    places = []
    for name, art in made:
        h, w = art.shape[:2]
        if x + w + GAP > width:
            x, y, row = GAP, y + row + GAP, 0
        places.append((name, art, x, y))
        x, row = x + w + GAP, max(row, h)
    sheet = np.zeros((y + row + GAP, width, 4), np.uint8)
    for name, art, x, y in places:
        h, w = art.shape[:2]
        sheet[y:y + h, x:x + w] = art
        if name in REPEATS:
            sheet[y - 1, x:x + w], sheet[y + h, x:x + w] = art[-1], art[0]
        elif name == "beam_cap":
            sheet[y - 1, x:x + w] = art[0]
    Image.fromarray(sheet, "RGBA").save(os.path.join(out, "shots.png"), optimize=True)
    with open(os.path.join(out, "shots.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write("scale %d\n" % SCALE)
        for name, art, x, y in sorted(places, key=lambda p: p[0]):
            f.write("%s %d %d %d %d\n" % (name, x, y, art.shape[1], art.shape[0]))
