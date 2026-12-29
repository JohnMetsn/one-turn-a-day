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
COLOURS = list(film.STOPS)
SIZE = {'emery': (200, 228), 'gabbro': (260, 260), 'chalk': (180, 180)}
BW = ('aplite', 'diorite', 'flint')
MS, STEP = 50, 2          # every second film frame, 50 ms each: phones slow down shorter ones
def wedge(size, sweep):
    w, h = size; k = min(w, h) / 200
    y, x = np.mgrid[0:h, 0:w]; x = x - w / 2 + .5; y = y - h / 2 + .5
    a = (np.degrees(np.arctan2(x, -y)) - film.MINUTE * 6) % 360
    t = math.radians(film.MINUTE * 6 + sweep); along = x * math.sin(t) - y * math.cos(t); side = abs(x * math.cos(t) + y * math.sin(t))
    return (a < sweep) | ((along > -20 * k) & (side < 9 * k)) | (x * x + y * y < 170 * k * k)
for pl in names:
    src = 'flint' if pl in BW else pl; size = SIZE.get(pl, (144, 168))
    film.STOPS[:] = [(h, n, ('FF5500', '000055')[i % 2]) for i, (h, n, c) in enumerate(COLOURS)] if pl in BW else COLOURS
    root = os.environ.get('CAPTURES', '.') if not os.path.isdir('capture/' + src) else '.'
    def shot(s):
        a = np.asarray(Image.open(os.path.join(root, film.path(src, s))).convert('RGB')); assert a.shape[1::-1] == size, (pl, a.shape); return a
    seq = film.shots(); per = len(seq) // 8; frames, times = [], []
    for seg in range(8):
        part = seq[seg * per:(seg + 1) * per]; hold = sum(film.HOLD); moves = part[hold:]
        pick = [(part[0], 500), (part[film.HOLD[0]], 700)] + [(m, MS) for m in moves[1::STEP]]
        for (old, new, sweep, _), ms in pick:
            a = shot(old).copy()
            if new: m = wedge(size, sweep) if sweep < 360 else np.ones(size[::-1], bool); a[m] = shot(new)[m]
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
