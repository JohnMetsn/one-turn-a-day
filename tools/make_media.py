#!/usr/bin/env python3
"""Store pictures, banners, icons and the Reddit film for One Turn a Day, from the frames taken by tools/capture.py.

Run: uv run --with pillow --with numpy --with imageio-ffmpeg python tools/make_media.py stills|film
"""
import glob, math, os, shutil, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import film
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
SERIF = glob.glob('fonts-src/*incho*.ttf')[0]
SANS = 'fonts-src/Inter-SemiBold.ttf'
BG, INK, SOFT = (233, 229, 221), (28, 26, 24), (120, 113, 103)
W, H = 1280, 720
def serif(n): return ImageFont.truetype(SERIF, n)
def sans(n): return ImageFont.truetype(SANS, n)
def shot(pl, s): return Image.open(film.path(pl, s)).convert('RGB')
def still(pl, name): return shot(pl, next(s[1:] for s in film.STILLS if s[0] == name))

# ---------------------------------------------------------------- watches, drawn 4x and reduced
def body(pl, s, shadow=True):
    """Empty watch at screen scale s: (image, screen offset, screen mask)."""
    k = 4; sw, sh = (200, 228) if pl == 'emery' else (260, 260); m = 46
    w, h = sw * s, sh * s; b = 24 * s / 2
    bw, bh = int(w + 2 * b), int(h + 2 * b * 1.15)
    im = Image.new('RGBA', ((bw + 2 * m) * k, (bh + 2 * m) * k)); d = ImageDraw.Draw(im); o = m * k
    def rr(i, r, c, **q): d.rounded_rectangle((o + i * k, o + i * k, o + (bw - i) * k - 1, o + (bh - i) * k - 1), radius=r * k, fill=c, **q)
    def el(i, c, **q): d.ellipse((o + i * k, o + i * k, o + (bw - i) * k - 1, o + (bh - i) * k - 1), fill=c, **q)
    bt = 7 * s / 2
    def button(x, y0, y1): d.rounded_rectangle((o + x * k, o + y0 * k, o + (x + bt * 2) * k, o + y1 * k), radius=3 * k, fill=(74, 73, 72, 255))
    for a, z in ((.2, .34), (.42, .58), (.66, .8)): 
        if pl == 'emery' or a == .42: button(bw - bt, bh * a, bh * z)
        else:  # on the round case the outer buttons follow the edge
            g = Image.new('RGBA', im.size); c = (o + bw * k / 2, o + bw * k / 2)
            ImageDraw.Draw(g).rounded_rectangle((o + (bw - bt) * k, c[1] - bw * .07 * k, o + (bw + bt) * k, c[1] + bw * .07 * k), radius=3 * k, fill=(74, 73, 72, 255))
            im.alpha_composite(g.rotate(33 if a < .4 else -33, Image.BICUBIC, center=c))
    button(-bt, bh * .42, bh * .58)
    if pl == 'emery': rr(0, 40 * s / 2, (58, 57, 56, 255)); rr(3, 37 * s / 2, (38, 37, 37, 255)); rr(b * .62, 27 * s / 2, (0, 0, 0, 255))
    else:
        bh = bw; el(0, (58, 57, 56, 255)); el(3, (38, 37, 37, 255)); el(b * .62, (0, 0, 0, 255))
    im = im.resize((im.width // k, im.height // k), Image.LANCZOS)
    if shadow:
        a = im.getchannel('A').filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * .34))
        base = Image.new('RGBA', im.size, (40, 32, 22, 0)); base.putalpha(a); out = Image.new('RGBA', im.size); out.alpha_composite(base, (0, 0))
        out = Image.fromarray(np.roll(np.asarray(out), 14, 0)); out.alpha_composite(im); im = out
    mk = Image.new('L', (int(w) * 4, int(h) * 4), 0 if pl == 'gabbro' else 255)
    if pl == 'gabbro': ImageDraw.Draw(mk).ellipse((0, 0, mk.width - 1, mk.height - 1), fill=255)
    return im, (int(m + b), int(m + b * (1.15 if pl == 'emery' else 1))), mk.resize((int(w), int(h)), Image.LANCZOS)
def put(canvas, pl, screen, xy, s, parts):
    im, off, mk = parts
    canvas.paste(im, xy, im)
    canvas.paste(screen.resize(mk.size, Image.NEAREST if s == int(s) else Image.LANCZOS), (xy[0] + off[0], xy[1] + off[1]), mk)

# ---------------------------------------------------------------- store
STORE = {'orange': 1, 'navy': 2, 'ivory': 3, 'racing_green': 4, 'black': 5}
def stills():
    v = __import__('json').load(open('package.json'))['version']
    up = 'store/upload-' + v; os.makedirs(up, exist_ok=True)
    for pl, folder in (('emery', 'store-time2'), ('gabbro', 'store-round2')):
        os.makedirs('store/' + folder, exist_ok=True)
        for name, i in STORE.items():
            still(pl, name).save(f'store/{folder}/{i}_{name}.png'); shutil.copy(f'store/{folder}/{i}_{name}.png', f'{up}/{pl}_{i}_{name}.png')
    # the older watches; the black and white ones draw alike
    os.makedirs('store/older', exist_ok=True)
    for pl in ('basalt', 'chalk', 'flint', 'aplite', 'diorite'):
        for q in film.OLDER:
            shot('flint' if pl in ('aplite', 'diorite') else pl, q[1:]).save(f'store/older/{pl}_{q[0]}.png'); shutil.copy(f'store/older/{pl}_{q[0]}.png', up)
    # icon: the round dial on its own
    k = still('gabbro', 'orange')
    for n, name in ((144, 'icon_large_144'), (80, 'icon_small_80')):
        m = Image.new('L', (1040, 1040)); ImageDraw.Draw(m).ellipse((2, 2, 1037, 1037), fill=255)
        q = k.resize((n, n), Image.LANCZOS).convert('RGBA'); q.putalpha(m.resize((n, n), Image.LANCZOS)); q.save(f'store/{name}.png')
    # banners: the title, then the dial in five colours, the orange one in front
    for pl, name in (('emery', 'banner_time2'), ('gabbro', 'banner_round2')):
        b = Image.new('RGB', (720, 320), BG); d = ImageDraw.Draw(b)
        fan = [('racing_green', .62, 640), ('navy', .74, 566), ('ivory', .86, 476), ('orange', 1.0, 362)]
        if pl == 'gabbro': fan = [('racing_green', .5, 648), ('navy', .6, 588), ('ivory', .7, 508), ('orange', .8, 396)]
        for col, s, cx in fan:
            p = body(pl, s); put(b, pl, still(pl, col), (cx - p[0].width // 2, 160 - p[0].height // 2), s, p)
        d.text((34, 88), 'One Turn', font=serif(43), fill=INK); d.text((34, 134), 'a Day', font=serif(43), fill=INK)
        d.text((36, 202), '24 or 12 hours,', font=sans(16), fill=SOFT); d.text((36, 224), 'in any colour you like', font=sans(16), fill=SOFT)
        b.save(f'store/{name}.png')

# ---------------------------------------------------------------- film
def wedge(pl, sweep):
    """Mask of what the minute hand has already wiped: from its resting place clockwise, a little ahead of the hand."""
    w, h = (200, 228) if pl == 'emery' else (260, 260)
    y, x = np.mgrid[0:h, 0:w]; x = x - w / 2 + .5; y = y - h / 2 + .5
    a = (np.degrees(np.arctan2(x, -y)) - film.MINUTE * 6) % 360
    t = math.radians(film.MINUTE * 6 + sweep); along = x * math.sin(t) - y * math.cos(t); side = abs(x * math.cos(t) + y * math.sin(t))
    return Image.fromarray((((a < sweep) | ((along > -20) & (side < 9)) | (x * x + y * y < 170)) * 255).astype('uint8'))
def screen(pl, old, new, sweep):
    im = shot(pl, old)
    if new: im.paste(shot(pl, new), (0, 0), wedge(pl, sweep) if sweep < 360 else None)
    return im
def make_film():
    os.makedirs('store/reddit', exist_ok=True)
    s = 2; parts = {pl: body(pl, s) for pl in ('emery', 'gabbro')}
    base = Image.new('RGB', (W, H), BG); xy = {}
    we, wg = parts['emery'][0].width, parts['gabbro'][0].width; x = (W - we - wg + 40) // 2; cy = 306
    xy['emery'] = (x, cy - parts['emery'][0].height // 2); xy['gabbro'] = (x + we - 40, cy - parts['gabbro'][0].height // 2)
    d0 = ImageDraw.Draw(base)
    left, right = xy['emery'][0] + 46, xy['gabbro'][0] + wg - 46
    seq = film.shots(); frames = []; last = None
    for old, new, sweep, seg in seq:
        key = (old, new, sweep)
        if key == last: frames[-1][1] += film.FRAME_MS; continue
        last = key; f = base.copy()
        for pl in parts: put(f, pl, screen(pl, old, new, sweep), xy[pl], s, parts[pl])
        d = ImageDraw.Draw(f); y = 652
        now = seg if sweep < 180 else (seg + 1) % 8
        hhmm = '%02d:%02d' % (old[1] // 1000000, old[1] // 10000 % 100)
        d.text((left, y), 'One Turn a Day', font=serif(34), fill=INK, anchor='lm')
        for i, c in enumerate(hhmm): d.text((right - (93, 71, 54, 37, 15)[i] + 4, y), c, font=sans(32), fill=INK, anchor='mm')  # digits stay put
        d.text((right - 116, y + 1), film.STOPS[now][1], font=sans(24), fill=SOFT, anchor='rm')
        frames.append([f, film.FRAME_MS])
    print(len(frames), 'frames', sum(t for _, t in frames) / 1000, 's')
    frames[0][0].save('store/reddit/one-turn-a-day_still.png')
    # one shared palette keeps the still parts still, so the GIF stores only what moves
    sheet = Image.new('RGB', (W * 4, H * 6))
    pick = [i for i in range(0, len(frames), max(1, len(frames) // 24))][:24]
    for n, i in enumerate(pick): sheet.paste(frames[i][0], (n % 4 * W, n // 4 * H))
    small = lambda f: f.resize((960, 540), Image.LANCZOS)
    pal = sheet.quantize(colors=128, method=Image.MEDIANCUT, dither=Image.NONE)
    q = [small(f).quantize(palette=pal, dither=Image.NONE) for f, _ in frames]
    # unchanged pixels become transparent (index 255), which compresses far better
    arr = [np.asarray(i) for i in q]; colours = pal.getpalette()
    for n in range(1, len(q)):
        q[n] = Image.fromarray(np.where(arr[n] == arr[n - 1], 255, arr[n]).astype('uint8'), 'P'); q[n].putpalette(colours)
    q[0].save('store/reddit/one-turn-a-day.gif', save_all=True, append_images=q[1:], duration=[t for _, t in frames], loop=0, optimize=False, disposal=1, transparency=255)
    import imageio_ffmpeg
    p = subprocess.Popen([imageio_ffmpeg.get_ffmpeg_exe(), '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', '25', '-i', '-',
                          '-c:v', 'libx264', '-preset', 'medium', '-crf', '14', '-tune', 'animation', '-pix_fmt', 'yuv420p', '-movflags', '+faststart',
                          'store/reddit/one-turn-a-day.mp4'], stdin=subprocess.PIPE)
    for f, t in frames:
        raw = f.tobytes()
        for _ in range(t // film.FRAME_MS): p.stdin.write(raw)
    p.stdin.close(); print('mp4 exit', p.wait())
    s6 = Image.new('RGB', (1284, 1090)); at = 0; want = [0, 1.6, 2.2, 2.8, 8.2, 14.4]
    for n, w0 in enumerate(want):
        at = 0
        for f, t in frames:
            at += t / 1000
            if at > w0: break
        s6.paste(f.resize((640, 360), Image.LANCZOS), (n % 2 * 644, n // 2 * 364))
    s6.save(os.environ.get('SHEET', 'capture/film_sheet.png'))
if __name__ == '__main__': (make_film if sys.argv[1:] == ['film'] else stills)()
