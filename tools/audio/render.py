#!/usr/bin/env python3
"""Renders the sounds of the game into assets/baked/sounds.

    pip install numpy scipy
    python3 tools/audio/render.py [name ...]     # nothing for all of them

Each take has a seed of its own, so a sound that is left alone comes out the same again."""
import sys
import wave
import zlib
from pathlib import Path

from kit import *
import kit
from sounds import SOUNDS

DEST = Path(__file__).resolve().parents[2] / 'assets' / 'baked' / 'sounds'


def loudness(x):
    """Rough loudness: the loudest 50 ms, with the lows counted less, as the ear does."""
    y = hp(x, 250)
    y = y + 0.5 * hp(y, 1800)
    n = int(0.05 * SR)
    return np.sqrt((np.convolve(y ** 2, np.ones(n) / n, 'same') if len(y) > n else np.array([np.mean(y ** 2)])).max())


def soft(x):
    """Leaves everything under 0.6 alone and rounds off what is above it."""
    a = np.abs(x)
    return np.where(a < 0.6, x, np.sign(x) * (0.6 + 0.38 * np.tanh((a - 0.6) / 0.38)))


def render(name):
    make, takes, level = SOUNDS[name]
    for take in range(takes):
        kit.seed(zlib.crc32(name.encode()) + take)
        x = trim(hp(make(), 28))
        x = soft(x * 0.22 / loudness(x) * 10 ** (level / 20))
        with wave.open(str(DEST / f'{name}_{take}.wav'), 'wb') as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(SR)
            w.writeframes((x * 32767).astype('<i2').tobytes())
        print(f'{name}_{take}: {len(x) / SR:.2f} s, peak {np.abs(x).max():.2f}')


if __name__ == '__main__':
    DEST.mkdir(parents=True, exist_ok=True)
    names = sys.argv[1:] or list(SOUNDS)
    if names == list(SOUNDS):
        for old in DEST.glob('*.wav'):
            old.unlink()
    for name in names:
        render(name)
