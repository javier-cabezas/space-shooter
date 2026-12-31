#!/usr/bin/env python3
"""Renders the music of the game into assets/baked/music.

    pip install numpy scipy numba soundfile
    python3 tools/audio/music/render.py [name ...]     # nothing for all of it, a few minutes

A piece that goes round is written from its clean start to four bars into the second time round, where what rang on
past the end is over the start. The game goes back by one length from there (src/audio/music.cpp)."""

import sys
from pathlib import Path

import numpy as np
import soundfile

import instruments
import synth
from pieces import PIECES
from synth import SR, lufs

DEST = Path(__file__).resolve().parents[3] / 'assets' / 'baked' / 'music'
GAIN = 2.0  # the files are this much louder than what the pieces are balanced to; kFileGain in the game takes it back
LEAD_IN = 4  # bars; the game sees it from how much longer the file is than the piece


def compute(name):
    """The song and its samples, 2 x N, ready to be written."""
    make, goes_round, level, seed = PIECES[name]
    synth.rng.bit_generator.state = np.random.default_rng(seed).bit_generator.state
    instruments._cache.clear()
    s, x = make()
    x = s.master(x, level)
    if goes_round:
        lead_in = round(LEAD_IN * 4 * 60 / s.bpm * SR)
        y = np.zeros((2, s.len + lead_in))
        n = min(x.shape[1], y.shape[1])
        y[:, :n] += x[:, :n]
        y[:, s.len :] += x[:, :lead_in]
        x = y
    return s, x


def render(name):
    s, x = compute(name)
    path = DEST / f'{name}.ogg'
    y = (x * GAIN).T.astype(np.float32)
    with soundfile.SoundFile(path, 'w', SR, 2, format='OGG', subtype='VORBIS', compression_level=0.45) as f:
        for i in range(0, len(y), SR):  # a long write at once overflows the encoder's stack
            f.write(y[i : i + SR])
    print(
        f'{name}: {len(y) / SR:.1f} s, {lufs(x):.1f} LUFS, peak {np.abs(y).max():.2f}, {path.stat().st_size / 1e6:.2f} MB'
    )


if __name__ == '__main__':
    DEST.mkdir(parents=True, exist_ok=True)
    for name in sys.argv[1:] or PIECES:
        render(name)
