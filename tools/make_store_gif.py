#!/usr/bin/env python3
"""Animated first pictures for the store: the dial wiped from colour to colour, native pixels, from the frames of tools/capture.py.

Run: uv run --with pillow --with numpy python tools/make_store_gif.py [platform ...]     (CAPTURES=dir to read them from elsewhere)
Writes store/animated/<platform>_0_colours.gif. Black and white watches draw alike, so all three use the frames of flint.
"""
import math, os, sys
import numpy as np
from PIL import Image
names = sys.argv[1:] or ['emery', 'gabbro', 'basalt', 'chalk', 'aplite', 'diorite', 'flint']
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import film
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
SIZE = {'emery': (200, 228), 'gabbro': (260, 260), 'chalk': (180, 180)}
BW = ('aplite', 'diorite', 'flint')
SPREAD = [v for i, v in enumerate(film.WIPE) if not i or v // 25 > film.WIPE[i - 1] // 25]
HUB = {'emery': 11, 'gabbro': 13, 'chalk': 9}
def turned(size, sweep):
    """What the hand has already passed, clockwise from its resting place, and the distance from the centre."""
    w, h = size; y, x = np.mgrid[0:h, 0:w]; x = x - w / 2; y = y - h / 2
    return (np.degrees(np.arctan2(x, -y)) - film.MINUTE * 6) % 360 < sweep, np.hypot(x, y)
def most(pics):
    """The dial without its minute hand: what most of the pictures show at each pixel."""
    a = np.stack([(p[..., 0].astype(int) << 16) | (p[..., 1].astype(int) << 8) | p[..., 2] for p in pics])
    n = (a[:, None] == a[None]).sum(1).argmax(0); return np.take_along_axis(np.stack(pics), n[None, ..., None], 0)[0]
def grow(m, n):
    for _ in range(n): m = m | np.roll(m, 1, 0) | np.roll(m, -1, 0) | np.roll(m, 1, 1) | np.roll(m, -1, 1)
    return m
for pl in names:
    src = 'flint' if pl in BW else pl; size = SIZE.get(pl, (144, 168))
    root = os.environ.get('CAPTURES', '.') if not os.path.isdir('capture/' + src) else '.'
    def shot(s):
        a = np.asarray(Image.open(os.path.join(root, film.path(src, s))).convert('RGB')); assert a.shape[1::-1] == size, (pl, a.shape); return a
    plates = {}
    def plate(s):
        k = s[:2]
        if k not in plates: plates[k] = most([shot(s[:-1] + (v,)) for v in SPREAD])
        return plates[k]
    frames, times = [], []
    for old, new, sweep, ms in film.wipes(['FF5500', '000055'] if pl in BW else [c for _, _, c in film.STOPS]):
        a = shot(old).copy()
        if new:
            was, now, hand = plate(old), plate(new), shot(new)
            face = np.array([int(new[0][i:i + 2], 16) for i in (0, 2, 4)]) if pl not in BW else now[size[1] // 2 - 20, size[0] // 2 + 4]
            m, r = turned(size, sweep); a = np.where((m | (r < HUB.get(pl, 8)))[..., None], now, was)
            m = grow((hand != now).any(2) & (hand != face).any(2), 2); a[m] = hand[m]
        if frames and np.array_equal(frames[-1], a): times[-1] += ms
        else: frames.append(a); times.append(ms)
    # one palette for all frames, exact colours; unchanged pixels are transparent
    cols = np.unique(np.concatenate([np.unique(f.reshape(-1, 3), axis=0) for f in frames]), axis=0); assert len(cols) < 255, len(cols)
    key = lambda f: (f[..., 0].astype(int) << 16) | (f[..., 1].astype(int) << 8) | f[..., 2]
    ks = key(cols); idx = [np.searchsorted(ks, key(f)).astype('uint8') for f in frames]; T = len(cols)
    pal = cols.astype('uint8').tobytes() + b'\0' * (768 - 3 * T); ims = []
    for i, x in enumerate(idx):
        y = x if i == 0 else np.where(x == idx[i - 1], T, x).astype('uint8')
        im = Image.fromarray(y, 'P'); im.putpalette(pal); ims.append(im)
    os.makedirs('store/animated', exist_ok=True); p = 'store/animated/%s_0_colours.gif' % pl
    ims[0].save(p, save_all=True, append_images=ims[1:], duration=times, loop=0, transparency=T, disposal=1, optimize=False)
    # read it back: every picture must be exactly the watch's own
    g = Image.open(p); assert g.n_frames == len(frames), (g.n_frames, len(frames))
    for i, f in enumerate(frames): g.seek(i); assert np.array_equal(np.asarray(g.convert('RGB')), f), (pl, i)
    print('%s: %s, %d frames, %.1f s, %d kB' % (pl, size, len(frames), sum(times) / 1000, os.path.getsize(p) // 1024))
