"""Bakes the printed dial into 4-bit indexed bitmaps, one per watch, recoloured on the watch through the palette.
Indices 0..3 run from dial colour to ink; 4 is black (outside the rounded dial), 5 and 6 smooth that edge.
  gabbro (Round 2): round dial.   emery (Time 2): own composition, every scale follows the rectangular screen edge.
On both, ticks lie on true rays from the centre, so the hands point exactly at them.
Run with the pebble-tool venv python (needs Pillow): bake.py [preview folder]"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont, ImageChops
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
S = 8  # supersampling
SERIF, SANS, BLACK = 'ShipporiMinchoB1-ExtraBold.ttf', 'Inter-SemiBold.ttf', 'Inter-Black.ttf'
def font(n, size): return ImageFont.truetype(os.path.join(ROOT, 'fonts-src', n), size)

KINDS = ('battery', 'phone', 'rain', 'uv', 'event', 'minutes', 'date', 'tempc', 'tempf', 'steps')  # order = S_SUB on the watch
def pack(px): return bytes(px[i] << 4 | px[i + 1] for i in range(0, len(px), 2))

class Dial:
    """All coordinates are display pixels relative to the centre, y down."""
    def __init__(self, W, H, corner=None):
        self.W, self.H, self.corner = W, H, corner
        self.full = Image.new('L', (W * S, H * S), 0); self.soft = self.full.copy(); self.ink(True)
    def ink(self, full):
        """full: what is read at a glance. Otherwise the fine print: present up close, one tone quieter than the hands."""
        self.img = self.full if full else self.soft; self.d = ImageDraw.Draw(self.img)
    def P(self, x, y): return (x + self.W / 2) * S, (y + self.H / 2) * S
    def edge(self, a, inset):
        """Point where the ray at angle a (degrees from 12) meets the outline moved in by inset."""
        t = math.radians(a); sx, sy = math.sin(t), -math.cos(t)
        if self.corner is None: r = self.W / 2 - inset; return sx * r, sy * r
        hx, hy, c = self.W / 2 - inset, self.H / 2 - inset, max(3, self.corner - inset)
        lo, hi = 0, 300
        for _ in range(30):
            m = (lo + hi) / 2; qx, qy = abs(sx * m) - hx + c, abs(sy * m) - hy + c
            sd = math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - c
            if sd < 0: lo = m
            else: hi = m
        return sx * lo, sy * lo
    def poly(self, pts): self.d.polygon([self.P(*p) for p in pts], fill=255)
    def line(self, p, q, wd):
        dx, dy = q[0] - p[0], q[1] - p[1]; l = math.hypot(dx, dy); nx, ny = -dy / l * wd / 2, dx / l * wd / 2
        self.poly([(p[0] - nx, p[1] - ny), (q[0] - nx, q[1] - ny), (q[0] + nx, q[1] + ny), (p[0] + nx, p[1] + ny)])
    def bar(self, a, i0, i1, wd): self.line(self.edge(a, i0), self.edge(a, i1), wd)
    def path(self, a0, a1, inset, wd):
        n = max(2, int((a1 - a0) / .5)); pts = [self.edge(a0 + (a1 - a0) * k / n, inset) for k in range(n + 1)]
        self.d.line([self.P(*p) for p in pts], fill=255, width=round(wd * S), joint='curve')
    def circle(self, x, y, r, wd):
        o = r + wd / 2; self.d.ellipse([*self.P(x - o, y - o), *self.P(x + o, y + o)], outline=255, width=round(wd * S))
    def text(self, s, x, y, fn, cap, rot=0, track=0.0, sx=1.0):
        b = font(fn, 1000).getbbox('H' if s[0].isalpha() else '0', anchor='ls')
        f = font(fn, int(cap * S * 1000 / -b[1])); adv = [f.getlength(c) + track * S for c in s]
        pad = int(cap * S); t = Image.new('L', (int(sum(adv) - track * S) + 2 * pad, 3 * pad), 0); q = pad
        for c, a in zip(s, adv): ImageDraw.Draw(t).text((q, 2 * pad), c, font=f, fill=255, anchor='ls'); q += a
        if sx != 1: t = t.resize((int(t.width * sx), t.height), Image.LANCZOS)
        if rot: t = t.rotate(-rot, Image.BICUBIC, expand=True)
        cx, cy = self.P(x, y); bx, by = int(cx - t.width / 2), int(cy - t.height / 2)
        self.img.paste(ImageChops.lighter(self.img.crop((bx, by, bx + t.width, by + t.height)), t), (bx, by))
    def arc_text(self, s, r, cap, gap):
        f = font(SERIF, 1000); k = cap / -f.getbbox('H', anchor='ls')[1]
        adv = [f.getlength(c) * k + gap for c in s]; q = -sum(adv) / 2
        for c, a in zip(s, adv):
            ang = (q + a / 2) / r; q += a
            if c != ' ': self.text(c, math.sin(ang) * r, -math.cos(ang) * r, SERIF, cap, rot=math.degrees(ang))
    def combs(self, i_line, i_tip, span, teeth):
        """The chronograph's signature: one little comb per second all the way round."""
        for m in range(60):
            a0 = m * 6 + 3 - span / 2
            for k in range(teeth): self.bar(a0 + span * k / (teeth - 1), i_line, i_tip, 1.0)
            self.path(a0 - .25, a0 + span + .25, i_line, 1.1)
    def subdial(self, x, y, r, labels, cap, n):
        self.ink(True); self.circle(x, y, r, 1.3)
        for k in range(n):
            t = math.radians(k * 360 / n); major = k % (2 if n == 12 else 5) == 0; l0 = r * (.82 if major else .89)
            self.ink(major)
            self.line((x + math.sin(t) * l0, y - math.cos(t) * l0), (x + math.sin(t) * r, y - math.cos(t) * r), 1.8 if major else 1)
        self.ink(False)
        for lab, a in zip(labels, (0, 120, 240)):
            t = math.radians(a); self.text(lab, x + math.sin(t) * .53 * r, y - math.cos(t) * .53 * r, SANS, cap, track=.2)
        self.ink(True)
    def gauge(self, x, y, r, kind, cap):
        """Right subdial as a 240-degree gauge: labels sit where the original has 20/30/10, a small icon says what it is."""
        labels, n, every = {'uv': (('6', '12', '0'), 12, 6), 'event': (('15', '30', '0'), 6, 3), 'tempc': (('10', '40', '-20'), 12, 6), 'steps': (('5k', '10k', '0'), 10, 5)}.get(kind, (('50', '100', '0'), 10, 5))
        self.ink(True); self.circle(x, y, r, 1.3)
        for k in range(n + 1):
            t = math.radians(240 + 240 * k / n); major = k % every == 0; l0 = r * (.8 if major else .88); self.ink(major)
            self.line((x + math.sin(t) * l0, y - math.cos(t) * l0), (x + math.sin(t) * r, y - math.cos(t) * r), 1.8 if major else 1)
        self.ink(False)
        for lab, a in zip(labels, (0, 120, 240)):
            t = math.radians(a); q = .48 if len(lab) > 2 else .53
            self.text(lab, x + math.sin(t) * q * r, y - math.cos(t) * q * r, SANS, cap * (.9 if len(lab) > 2 else 1), track=0)
        self.ink(True); self.icon(kind, x, y + r * .66, r / 26.5)
    def icon(self, kind, x, y, k):
        def box(x0, y0, x1, y1, fill=False, rad=1.0):
            self.d.rounded_rectangle([*self.P(x + x0 * k, y + y0 * k), *self.P(x + x1 * k, y + y1 * k)], rad * k * S,
                                     fill=255 if fill else 0, outline=255, width=round(1.15 * S))
        def dot(cx, cy, q): self.d.ellipse([*self.P(x + (cx - q) * k, y + (cy - q) * k), *self.P(x + (cx + q) * k, y + (cy + q) * k)], fill=255)
        if kind == 'battery': box(4.6, -1.3, 6, 1.3, True, .3); box(-5.4, -3, 4.8, 3); box(-3.4, -1.1, 1, 1.1, True, .2)
        elif kind == 'phone': box(-2.7, -4.6, 2.7, 4.6); box(-.9, 2.2, .9, 3, True, .2)
        elif kind == 'rain': dot(0, 1.4, 3); self.poly([(x - 2.6 * k, y), (x, y - 5 * k), (x + 2.6 * k, y)])
        elif kind == 'uv':
            dot(0, 0, 2.3)
            for a in range(0, 360, 45):
                s, c = math.sin(math.radians(a)), math.cos(math.radians(a)); self.line((x + s * 3.3 * k, y + c * 3.3 * k), (x + s * 5 * k, y + c * 5 * k), 1.1)
        elif kind == 'steps':  # two footprints
            for sx, sy in ((-2.4, .9), (2.4, -.9)):
                self.d.ellipse([*self.P(x + (sx - 1.7) * k, y + (sy - 3.4) * k), *self.P(x + (sx + 1.7) * k, y + (sy + 1) * k)], fill=255); dot(sx, sy + 2.6, 1.2)
        elif kind in ('tempc', 'tempf'): self.text('°' + kind[-1].upper(), x, y + k, SANS, 6.2 * k, track=.2)
        elif kind == 'event': box(-4.2, -3.6, 4.2, 4.2); box(-4.2, -3.6, 4.2, -1.4, True, .4)
    def save(self, name, crop=None):
        def cov(im): return im.resize((self.W, self.H), Image.BOX).tobytes()
        px = [max(min(3, int((v / 255) ** .8 * 3 + .5)), min(2, int((q / 255) ** .7 * 2 + .5))) for v, q in zip(cov(self.full), cov(self.soft))]
        if self.corner is not None:  # Time 2: everything behind the rounded corners is black, like the bezel
            m = Image.new('L', (self.W * S, self.H * S), 0)
            ImageDraw.Draw(m).rounded_rectangle([0, 0, self.W * S - 1, self.H * S - 1], self.corner * S, fill=255)
            px = [v if c > 212 else (4 if c < 43 else 5 if c < 128 else 6) for v, c in zip(px, cov(m))]
        if not crop: open(os.path.join(ROOT, 'resources/data', f'dial_{name}.bin'), 'wb').write(pack(px))
        if crop:  # the right subdial of this variant, patched into the dial on the watch
            x0, y0, w, h = crop
            return pack([v for y in range(y0, y0 + h) for v in px[y * self.W + x0:y * self.W + x0 + w]])
        if len(sys.argv) > 1:
            p = Image.new('P', (self.W, self.H)); p.putdata(px); p.putpalette([255, 85, 0, 170, 85, 0, 85, 0, 0, 0, 0, 0, 0, 0, 0, 85, 0, 0, 170, 85, 0])
            p.convert('RGB').resize((self.W * 3, self.H * 3), Image.NEAREST).save(f'{sys.argv[1]}/bake_{name}.png')

def scales(d, comb, inset, cap, ring, bar_w, bar_in):
    d.ink(False)
    d.combs(comb[0], comb[1], 4.1, 4)
    for m in range(1, 61):
        if m % 5: d.bar(m * 6, comb[1] + 4, ring - .4, 1.0)
    d.ink(True)
    d.path(0, 360, ring, 1.0)
    for m in range(5, 61, 5):
        a = m * 6
        rot = a if d.corner is None else {0: 0, 1: 90, 2: 180, 3: 270}[int(((a + 45) % 360) // 90)]
        d.text(str(m), *d.edge(a, inset), SANS, cap, rot=rot, track=.2)
    for q in range(1, 24, 2):  # odd hours: heavy bars straddling the ring
        if q * 15 not in (90, 270): d.bar(q * 15, comb[1] + 4.6, bar_in, bar_w)

NARROW = .87  # the original numerals are heavy but compact

# Three dials of one design, called '' (24 hours, midnight on top), '12' and 'noon' (24 hours, noon on top).
# On the 12-hour one every even hour of the day sits where its half stands on an ordinary clock.
def numeral(h, dial): return str(h // 2 if dial == '12' else h)
def words(dial): return ('TWELVE', 'TWO TURNS A DAY') if dial == '12' else ('TWENTY FOUR', 'ONE TURN A DAY')
def side(dial): return -1 if dial == 'noon' else 1  # noon on top: every numeral moves straight across the centre

def gabbro(kind, crop=None, dial=''):
    d = Dial(260, 260); R = 130
    scales(d, (3, 8), 16, 10.4, 23.4, 5, 32)
    for s in (-1, 1): d.line((s * 104.5, 0), (s * 97, 0), 7)
    for h in (24, 2, 4, 8, 10, 12, 14, 16, 20, 22):
        rr = {4: .71, 8: .71, 20: .68, 16: .68}.get(h, .685) * R
        x, y = side(dial) * math.sin(math.radians(h * 15)) * rr, -side(dial) * math.cos(math.radians(h * 15)) * rr
        if h in (4, 8, 16, 20): y += -1 if y < 0 else 2
        d.text(numeral(h, dial), x, y, BLACK, 21.5, track=-.6, sx=NARROW)
    d.subdial(-58, 0, 33, ('60', '20', '40'), 8.4, 12)
    if kind == 'minutes': d.subdial(58, 0, 33, ('30', '10', '20'), 8.4, 30)
    elif kind == 'date': d.circle(58, 0, 33, 1.3)  # the watch writes the day inside
    else: d.gauge(58, 0, 33, kind, 8.4)
    d.arc_text(words(dial)[0], 60, 9, .8)
    d.text('HOURS', 0, -44, SERIF, 7.4, track=1)
    d.text(words(dial)[1], 0, 50, SERIF, 7.6, track=.5)
    return d.save('gabbro' + dial, crop)

def emery(kind, crop=None, dial=''):
    d = Dial(200, 228, corner=34)
    scales(d, (2.2, 6.4), 14, 9, 20.6, 4.6, 27)
    for s in (-1, 1): d.line((s * 77.5, 0), (s * 72, 0), 6)
    for h, x, y in ((24, 0, -79), (2, 45, -79), (4, 66, -41), (8, 66, 41), (10, 45, 79), (12, 0, 79), (14, -45, 79), (16, -61, 41), (20, -60, -41), (22, -45, -79)):
        d.text(numeral(h, dial), x * side(dial), y * side(dial), BLACK, 21.5, track=-.6, sx=NARROW)
    d.subdial(-43.5, 0, 26.5, ('60', '20', '40'), 7.4, 12)
    if kind == 'minutes': d.subdial(43.5, 0, 26.5, ('30', '10', '20'), 7.4, 30)
    elif kind == 'date': d.circle(43.5, 0, 26.5, 1.3)
    else: d.gauge(43.5, 0, 26.5, kind, 7.4)
    d.arc_text(words(dial)[0], 55, 7.6, .5)
    d.text('HOURS', 0, -39.5, SERIF, 6.6, track=1)
    d.text(words(dial)[1], 0, 57.5, SERIF, 7, track=.4)
    return d.save('emery' + dial, crop)

for f, name, crop in ((gabbro, 'gabbro', (154, 97, 68, 68)), (emery, 'emery', (114, 85, 58, 58))):  # SUB_* in main.c
    for dial in ('', '12', 'noon'):
        f(KINDS[0], dial=dial)
        assert f(KINDS[0], crop) == f(KINDS[0], crop, dial), 'the subdial patches must fit every dial'
    open(os.path.join(ROOT, 'resources/data', f'subs_{name}.bin'), 'wb').write(b''.join(f(k, crop) for k in KINDS))
