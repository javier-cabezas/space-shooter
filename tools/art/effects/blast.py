"""Explosions, simulated: hot gas bursts out of a few pockets, rolls up, cools and turns into smoke.

A small fluid solver on a cube of N cells: semi-Lagrangian advection, a pressure solve by FFT that lets the
burning gas expand, and vorticity confinement to keep the curls sharp. Space has no up, so nothing rises.
The frames are seen from straight above, with the light of the style guide (upper left) on the smoke.
"""

import numpy as np
from scipy import fft
from scipy.ndimage import gaussian_filter, map_coordinates

LIGHT = (0.75, 0.55)  # how far light goes right and away from the viewer for each cell it goes down


def _noise(rng, n, scale):
    """Smooth noise about 0 with a spread of 1, `scale` cells from one lump to the next."""
    a = gaussian_filter(rng.standard_normal((n, n, n)).astype(np.float32), scale, mode="wrap")
    return a / a.std()


def _curl(v):
    d = lambda f, axis: (np.roll(f, -1, axis) - np.roll(f, 1, axis)) * 0.5
    return np.stack([d(v[2], 1) - d(v[1], 2), d(v[0], 2) - d(v[2], 0), d(v[1], 0) - d(v[0], 1)])


class Gas:
    def __init__(self, n, seed, pockets, spread, size, rough, kick):
        """`pockets` of burning gas, up to `spread` of the cube from its middle, each `size` of it across."""
        rng = np.random.default_rng(seed)
        self.n = n
        self.grid = np.stack(np.meshgrid(*[np.arange(n, dtype=np.float32)] * 3, indexing="ij"))
        at = (self.grid - (n - 1) / 2) / n
        fuel = np.zeros((n, n, n), np.float32)
        turn = rng.uniform(0, 2 * np.pi)
        for i in range(pockets):
            # One in the middle and the rest all round it, evenly but not quite.
            up = 1.0 - 2.0 * i / pockets
            a = turn + i * 2.39996
            way = np.array([np.sqrt(1.0 - up * up) * np.cos(a), np.sqrt(1.0 - up * up) * np.sin(a), up])
            way = (way + 0.35 * rng.standard_normal(3)) * (0.0 if i == 0 else rng.uniform(0.6, 1.0) * spread)
            r = size * (1.0 if i == 0 else rng.uniform(0.45, 0.85))
            d = np.sqrt(sum((at[k] - way[k]) ** 2 for k in range(3)))
            fuel = np.maximum(fuel, np.clip(1.5 - d / r, 0, 1))
        fuel *= np.clip(1.0 + rough * (0.6 * _noise(rng, n, n / 26) + 0.4 * _noise(rng, n, n / 60)), 0, 2.2)
        self.fuel, self.heat, self.smoke = fuel, fuel * 1.0, fuel * 0.9
        out = at / np.maximum(np.sqrt((at**2).sum(0)), 0.02)
        burst = 1.0 + 0.9 * _noise(rng, n, n / 14)
        self.vel = (out * burst * fuel + 0.35 * np.stack([_noise(rng, n, n / 20) for _ in range(3)]) * (fuel > 0)) * n * kick
        k = fft.fftfreq(n).astype(np.float32) * 2 * np.pi
        kz = fft.rfftfreq(n).astype(np.float32) * 2 * np.pi
        self.k = np.stack(np.meshgrid(np.sin(k), np.sin(k), np.sin(kz), indexing="ij"))
        self.k2 = (self.k**2).sum(0)
        self.k2[self.k2 < 1e-6] = np.inf

    def _carry(self, f, back):
        return map_coordinates(f, back, order=1, mode="constant", prefilter=False, output=np.float32)

    def step(self, expand, cool, drag, swirl):
        # Burning gas pushes outwards; everywhere else the flow neither gathers nor thins out.
        source = expand * self.fuel
        w = _curl(self.vel)
        size = np.sqrt((w**2).sum(0))
        grad = np.stack(np.gradient(size))
        grad /= np.sqrt((grad**2).sum(0)) + 1e-4
        self.vel += swirl * np.cross(grad, w, axis=0)
        hat = np.stack([fft.rfftn(v, workers=1) for v in self.vel])
        div = 1j * (self.k * hat).sum(0) - fft.rfftn(source, workers=1)
        hat += 1j * self.k * div / self.k2
        self.vel = np.stack([fft.irfftn(h, s=(self.n,) * 3, workers=1) for h in hat]).astype(np.float32) * drag
        back = self.grid - self.vel
        thin = 1.0 / (1.0 + source)
        self.vel = np.stack([self._carry(v, back) for v in self.vel])
        self.fuel = self._carry(self.fuel, back) * 0.72
        self.heat = self._carry(self.heat * thin**0.35, back)
        self.heat -= cool * self.heat**2 + cool * 0.12
        np.maximum(self.heat, 0, out=self.heat)
        self.smoke = self._carry(self.smoke * thin**0.55, back)

    def picture(self, glow, thick, fade):
        """What it looks like: RGB with the light it gives off and takes in, and how much it hides."""
        n = self.n
        body = self.smoke * thick * fade * 64.0 / n
        lit = np.ones((n, n), np.float32)
        light = np.empty_like(body)
        x, z = np.meshgrid(np.arange(n, dtype=np.float32), np.arange(n, dtype=np.float32), indexing="ij")
        for y in range(n):  # down the screen, slice by slice
            light[:, y] = lit
            lit = map_coordinates(lit * np.exp(-0.9 * body[:, y]), [x - LIGHT[0], z - LIGHT[1]], order=1, mode="nearest", prefilter=False)
        h = np.clip(self.heat, 0, 1.6)
        # Black-body colours: dull red, orange, yellow, nearly white.
        fire = np.stack([np.clip(h * 3.2 - 0.22, 0, None) ** 1.35, np.clip(h * 2.1 - 0.20, 0, None) ** 1.75,
                         np.clip(h * 1.8 - 0.75, 0, None) ** 1.8])
        warm = np.array([1.0, 0.93, 0.86], np.float32)[:, None, None, None]
        cold = np.array([0.42, 0.52, 0.80], np.float32)[:, None, None, None]
        soot = 0.115 * (warm * light**1.4 * 1.5 + cold * 0.12)
        cover = 1.0 - np.exp(-body)
        seen = np.cumprod(np.concatenate([np.ones((n, n, 1), np.float32), 1.0 - cover[:, :, :-1]], axis=2), axis=2)
        rgb = ((soot * cover + fire * glow * cover) * seen).sum(3)
        alpha = 1.0 - seen[:, :, -1] * (1.0 - cover[:, :, -1])
        return np.moveaxis(rgb, 0, -1).transpose(1, 0, 2), alpha.T


def tone(rgb):
    """Rolls the brightest fire off towards white instead of clipping it."""
    over = np.maximum(rgb.max(-1, keepdims=True) - 1.0, 0.0)
    return 1.0 - np.exp(-1.35 * (rgb + 0.30 * over))


def frames(n, seed, count, steps, pockets, spread, size, rough, kick, expand, cool, drag, swirl, thick, glow=3.0):
    """`count` pictures, `steps` of the solver apart, of one blast as straight RGBA from 0 to 1."""
    gas = Gas(n, seed, pockets, spread, size, rough, kick)
    shots = []
    for i in range(count):
        for _ in range(steps):
            gas.step(expand, cool, drag, swirl)
        t = (i + 1) / count
        shots.append(gas.picture(glow, thick, min(1.0, (1.0 - t) / 0.70) ** 1.5))
    # Its middle in the middle of the frame, and nothing cut off hard at the edge.
    weight = sum(alpha for _, alpha in shots)
    yy, xx = np.mgrid[0:n, 0:n]
    move = [round((n - 1) / 2 - float((at * weight).sum() / weight.sum())) for at in (yy, xx)]
    edge = np.clip((1.0 - np.hypot(xx - (n - 1) / 2, yy - (n - 1) / 2) / (n / 2)) / 0.10, 0, 1)
    for rgb, alpha in shots:
        rgb = np.roll(tone(rgb) ** (1 / 1.5), move, axis=(0, 1))
        # Fire shines through as it is: what gives light covers at least as much as it is bright.
        cover = np.maximum(np.roll(alpha, move, axis=(0, 1)), rgb.max(-1))
        colour = np.where(cover[..., None] > 1e-3, rgb / np.maximum(cover, 1e-3)[..., None], 0)
        yield np.dstack([np.clip(colour, 0, 1), np.clip(cover * edge, 0, 1)])
