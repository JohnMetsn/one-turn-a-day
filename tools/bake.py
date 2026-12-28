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
    def mask(self):
        m = Image.new('L', (self.W * S, self.H * S), 0)
        ImageDraw.Draw(m).rounded_rectangle([0, 0, self.W * S - 1, self.H * S - 1], self.corner * S, fill=255)
        return m
    def turn(self, a):
        """Which way a minute number at angle a faces."""
        return a if self.corner is None else {0: 0, 1: 90, 2: 180, 3: 270}[int(((a + 45) % 360) // 90)]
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
    def text(self, s, x, y, fn, cap, rot=0, track=0.0, sx=1.0, thin=0):
        b = font(fn, 1000).getbbox('H' if s[0].isalpha() else '0', anchor='ls')
        f = font(fn, int(cap * S * 1000 / -b[1])); adv = [f.getlength(c) + track * S for c in s]
        pad = int(cap * S); t = Image.new('L', (int(sum(adv) - track * S) + 2 * pad, 3 * pad), 0); q = pad
        for c, a in zip(s, adv): ImageDraw.Draw(t).text((q, 2 * pad), c, font=f, fill=255, anchor='ls'); q += a
        if sx != 1: t = t.resize((int(t.width * sx), t.height), Image.LANCZOS)
        if thin: e = int(thin * S); t = ImageChops.darker(ImageChops.offset(t, e, 0), ImageChops.offset(t, -e, 0))  # slimmer upright strokes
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
            m = self.mask()
            px = [v if c > 212 else (4 if c < 43 else 5 if c < 128 else 6) for v, c in zip(px, cov(m))]
        if not crop and 'peek' not in name: open(os.path.join(ROOT, 'resources/data', f'dial_{name}.bin'), 'wb').write(pack(px))
        if crop:  # the right subdial of this variant, patched into the dial on the watch
            x0, y0, w, h = crop
            return pack([v for y in range(y0, y0 + h) for v in px[y * self.W + x0:y * self.W + x0 + w]])
        if len(sys.argv) > 1:
            p = Image.new('P', (self.W, self.H)); p.putdata(px); p.putpalette([255, 85, 0, 170, 85, 0, 85, 0, 0, 0, 0, 0, 0, 0, 0, 85, 0, 0, 170, 85, 0])
            p.convert('RGB').resize((self.W * 3, self.H * 3), Image.NEAREST).save(f'{sys.argv[1]}/bake_{name}.png')

def hour_marks(d, ring, long, wd):
    """The 12-hour dial: a bar at every hour, just inside the ring. 3 and 9 have theirs beside the subdials."""
    for h in range(1, 13):
        if h not in (3, 9) and not (BIG and h == 6): d.bar(h * 30, ring - 1, ring + long, wd)
def seat(d, dial, x, y, by):
    """On the 12-hour dial the numerals step back from the ring by this much, to leave room for the hour marks."""
    if dial != '12': return x, y
    if d.corner is None:
        if abs(x) > abs(y) * 1.2: return x - math.copysign(by * .6, x), y + math.copysign(1, y)  # these have a subdial below or above them
        l = math.hypot(x, y); return x * (1 - by / l), y * (1 - by / l)
    return (x, y - math.copysign(by, y)) if abs(y) / d.H > abs(x) / d.W * .9 else (x - math.copysign(by - 1.0, x), y)
def scales(d, comb, inset, cap, ring, bar_w, bar_in, dial='', hour=4.6):
    d.ink(False)
    d.combs(comb[0], comb[1], 4.1, 4)
    for m in range(1, 61):
        if m % 5: d.bar(m * 6, comb[1] + 4, ring - .4, 1.0)
    d.ink(True)
    d.path(0, 360, ring, 1.0)
    for m in range(5, 61, 5):
        a = m * 6
        d.text(str(m), *d.edge(a, inset), SANS, cap, rot=d.turn(a), track=.2)
    if dial == '12': return hour_marks(d, ring, hour, bar_w)
    for q in range(1, 24, 2):  # odd hours: heavy bars straddling the ring
        if q * 15 not in (90, 270): d.bar(q * 15, comb[1] + 4.6, bar_in, bar_w)

NARROW = .87  # the original numerals are heavy but compact
OPEN = dict(sx=1.1, thin=1)  # the lone 0: strokes like the others but wider inside, so it stays a 0 with the thin chronograph hand across it

# Three dials of one design, called '' (24 hours, midnight on top), '12' and 'noon' (24 hours, noon on top).
# On the 12-hour one every even hour of the day sits where its half stands on an ordinary clock.
def numeral(h, dial): return str(h // 2) if dial == '12' else '0' if h == 24 and ZERO else str(h)
ZERO = False  # 0 instead of 24, baked as a patch only
BIG = None  # a reading: the third subdial in full size, in place of the numeral at the bottom
def gone(h, dial): return BIG and h == (24 if dial == 'noon' else 12)
WORDS = True  # off only to find out which pixels the words take
def words(dial): return ('TWELVE', 'TWO TURNS A DAY') if dial == '12' else ('TWENTY FOUR', 'ONE TURN A DAY')
def side(dial): return -1 if dial == 'noon' else 1  # noon on top: every numeral moves straight across the centre

def gabbro(kind, crop=None, dial=''):
    d = Dial(260, 260); R = 130
    scales(d, (3, 8), 16, 10.4, 23.4, 5, 32, dial)
    for s in (-1, 1): d.line((s * 104.5, 0), (s * 97, 0), 7)
    for h in (24, 2, 4, 8, 10, 12, 14, 16, 20, 22):
        if gone(h, dial): continue
        rr = {4: .71, 8: .71, 20: .68, 16: .68}.get(h, .685) * R
        x, y = side(dial) * math.sin(math.radians(h * 15)) * rr, -side(dial) * math.cos(math.radians(h * 15)) * rr
        if h in (4, 8, 16, 20): y += -1 if y < 0 else 2
        x, y = seat(d, dial, x, y, 4)
        if dial == '12' and h == 20: x += 2
        d.text(numeral(h, dial), x, y, BLACK, 21.5, track=-.6, **(OPEN if ZERO and h == 24 else dict(sx=NARROW)))
    d.subdial(-58, 0, 33, ('60', '20', '40'), 8.4, 12)
    if kind == 'minutes': d.subdial(58, 0, 33, ('30', '10', '20'), 8.4, 30)
    elif kind == 'date': d.circle(58, 0, 33, 1.3)  # the watch writes the day inside
    else: d.gauge(58, 0, 33, kind, 8.4)
    big_sub(d, 'gabbro')
    if WORDS:
        d.arc_text(words(dial)[0], 60, 9, .8)
        d.text('HOURS', 0, -44, SERIF, 7.4, track=1)
        d.text(words(dial)[1], 0, 50, SERIF, 7.6, track=.5)
    return d.save('gabbro' + dial, crop)

def emery(kind, crop=None, dial=''):
    d = Dial(200, 228, corner=34)
    scales(d, (2.2, 6.4), 14, 9, 20.6, 4.6, 27, dial, 4.4)
    for s in (-1, 1): d.line((s * 77.5, 0), (s * 72, 0), 6)
    for h, x, y in ((24, 0, -79), (2, 45, -79), (4, 66, -41), (8, 66, 41), (10, 45, 79), (12, 0, 79), (14, -45, 79), (16, -61, 41), (20, -60, -41), (22, -45, -79)):
        if gone(h, dial): continue
        d.text(numeral(h, dial), *seat(d, dial, x * side(dial), y * side(dial), 4), BLACK, 21.5, track=-.6, **(OPEN if ZERO and h == 24 else dict(sx=NARROW)))
    d.subdial(-43.5, 0, 26.5, ('60', '20', '40'), 7.4, 12)
    if kind == 'minutes': d.subdial(43.5, 0, 26.5, ('30', '10', '20'), 7.4, 30)
    elif kind == 'date': d.circle(43.5, 0, 26.5, 1.3)
    else: d.gauge(43.5, 0, 26.5, kind, 7.4)
    big_sub(d, 'emery')
    if WORDS:
        d.arc_text(words(dial)[0], 55, 7.6, .5)
        d.text('HOURS', 0, -39.5, SERIF, 6.6, track=1)
        d.text(words(dial)[1], 0, 57.5, SERIF, 7, track=.4)
    return d.save('emery' + dial, crop)

# ---- Older watches: 144 x 168 (all but Time Round share one drawing, called flint) and the round 180 x 180 (chalk).
# Too small and partly black and white, so nothing is scaled down: fine print is drawn in whole pixels.
GLYPHS = {  # 5 rows each
    'A': '.XX. X..X XXXX X..X X..X', 'D': 'XXX. X..X X..X X..X XXX.', 'E': 'XXX X.. XX. X.. XXX', 'F': 'XXX X.. XX. X.. X..',
    'H': 'X..X X..X XXXX X..X X..X', 'L': 'X.. X.. X.. X.. XXX', 'N': 'X..X XX.X X.XX X..X X..X', 'O': '.XX. X..X X..X X..X .XX.', 'R': 'XXX. X..X XXX. X.X. X..X',
    'S': '.XX X.. .X. ..X XX.', 'T': 'XXX .X. .X. .X. .X.', 'U': 'X..X X..X X..X X..X .XX.', 'V': 'X.X X.X X.X X.X .X.', 'W': 'X...X X...X X.X.X XX.XX X...X', 'Y': 'X.X X.X .X. .X. .X.', ' ': '.. .. .. .. ..',
    '0': 'XXX X.X X.X X.X XXX', '1': '.X. XX. .X. .X. XXX', '2': 'XXX ..X XXX X.. XXX', '3': 'XXX ..X .XX ..X XXX', '4': 'X.X X.X XXX ..X ..X', '5': 'XXX X.. XXX ..X XXX',
    '6': 'XXX X.. XXX X.X XXX', '8': 'XXX X.X XXX X.X XXX', '%': 'X.X ..X .X. X.. X.X', '-': '... ... XXX ... ...', 'k': 'X.. X.X XX. X.X X.X', '°': '.X. X.X .X. ... ...', 'C': '.XX X.. X.. X.. .XX',
    'battery': 'XXXXXXXX. X......XX X.XXX..XX X......XX XXXXXXXX.', 'phone': 'XXXXX X...X X...X X...X X...X X.X.X XXXXX', 'rain': '..X.. ..X.. .XXX. XXXXX XXXXX .XXX.',
    'uv': '...X... .X...X. ..XXX.. X.XXX.X ..XXX.. .X...X. ...X...', 'event': '.X...X. XXXXXXX XXXXXXX X.....X X.....X XXXXXXX', 'steps': '....XX. .XX.XX. .XX.XX. .XX.... ....XX. .XX....',
}
def pixels(s, gap=1):
    """A line of fine print as a set of pixels with its size."""
    if s in GLYPHS: rows = GLYPHS[s].split(); return {(i, j) for j, r in enumerate(rows) for i, c in enumerate(r) if c == 'X'}, len(rows[0]), len(rows)
    out, x = set(), 0
    for c in s:
        g, w, _ = pixels(c); out |= {(x + i, j) for i, j in g}; x += w + gap
    return out, x - gap, 5
class Mono(Dial):
    def __init__(self, W, H, corner): super().__init__(W, H, corner); self.on, self.off = set(), set()
    def put(self, s, x, y, gap=1, clear=0):
        """Fine print centred at x, y (from the centre). `clear` keeps that many pixels around it free of other print."""
        g, w, h = pixels(s, gap); x0, y0 = math.floor(self.W / 2 + x - w / 2 + .5), math.floor(self.H / 2 + y - h / 2 + .5)
        if clear: self.off |= {(x0 + i, y0 + j) for i in range(-clear, w + clear) for j in range(-clear, h + clear)}
        self.on |= {(x0 + i, y0 + j) for i, j in g}
    def off_marks(self, x, y, w):
        """Takes away the marks where a minute number goes."""
        self.on = {(i, j) for i, j in self.on if abs(i + .5 - self.W / 2 - x) > w / 2 + 1 or abs(j + .5 - self.H / 2 - y) > 5}
    def notch(self, a, i0, i1, wide=False):
        """A mark on the edge in whole pixels: starts on the true ray, then runs straight in from the outline."""
        if self.corner is None:
            for k in range(int(i0 * 2), int(i1 * 2)): x, y = self.edge(a, k / 2 + .5); self.on.add((math.floor(self.W / 2 + x), math.floor(self.H / 2 + y)))
            return
        x, y = self.edge(a, 0); cx, cy = self.W / 2 - self.corner, self.H / 2 - self.corner
        if abs(x) > cx and abs(y) > cy: nx, ny = x - math.copysign(cx, x), y - math.copysign(cy, y); l = math.hypot(nx, ny); nx, ny = -nx / l, -ny / l
        elif abs(abs(x) - self.W / 2) < abs(abs(y) - self.H / 2): nx, ny = -math.copysign(1, x), 0
        else: nx, ny = 0, -math.copysign(1, y)
        for k in range(int(i0 * 2), int(i1 * 2)):
            q = k / 2 + .5; self.on.add((min(self.W - 1, math.floor(self.W / 2 + x + nx * q)), min(self.H - 1, math.floor(self.H / 2 + y + ny * q))))
    def save(self, name, crop=None):
        def cov(im): return im.resize((self.W, self.H), Image.BOX).tobytes()
        px = [3 if v > 127 else 0 for v in cov(self.full)]
        for x, y in self.off: px[y * self.W + x] = 0
        for x, y in self.on: px[y * self.W + x] = 3
        if self.corner is not None:
            m = self.mask()
            px = [v if c > 127 else 4 for v, c in zip(px, cov(m))]
        if crop:
            x0, y0, w, h = crop
            return pack([v for y in range(y0, y0 + h) for v in px[y * self.W + x0:y * self.W + x0 + w]])
        if 'peek' not in name: open(os.path.join(ROOT, 'resources/data', f'dial_{name}.bin'), 'wb').write(pack(px))
        if len(sys.argv) > 1:
            p = Image.new('L', (self.W, self.H)); p.putdata([255 if v == 0 else 0 for v in px]); p.resize((self.W * 4, self.H * 4), Image.NEAREST).save(f'{sys.argv[1]}/bake_{name}.png')
def small_sub(d, x, y0, r, kind, print_it=True):
    """A subdial of the small screens."""
    d.circle(x, y0, r, 1.4)
    if kind == 'date': return
    g = {'uv': (('6', '12', '0'), 12, 6), 'event': (('15', '30', '0'), 6, 3), 'tempc': (('10', '40', '-20'), 12, 6), 'steps': (('5k', '10k', '0'), 10, 5)}.get(kind, (('50', '100', '0'), 10, 5))
    if kind == 'seconds': labels, n, every, a0, span = ('60', '20', '40'), 12, 2, 0, 360
    elif kind == 'minutes': labels, n, every, a0, span = ('30', '10', '20'), 6, 1, 0, 360
    else: (labels, n, every), a0, span = g, 240, 240
    for k in range(n + (span < 360)):
        t = math.radians(a0 + span * k / n); l0 = r - (4 if k % every == 0 else 2.6)
        d.line((x + math.sin(t) * l0, y0 - math.cos(t) * l0), (x + math.sin(t) * r, y0 - math.cos(t) * r), 1.6 if k % every == 0 else 1)
    if not print_it: return  # no room for its small print
    for lab, a in zip(labels, (0, 120, 240)):
        t = math.radians(a); q = r * (.55 if a == 0 else .53); wide = len(lab) > 2
        d.put(lab, x + math.sin(t) * q - (2.5 if a == 120 and wide else 0) + (1.5 if a == 240 and wide else 0), y0 - math.cos(t) * q + (0 if a == 0 else 1))
    if kind not in ('minutes', 'seconds'): d.put({'tempc': '°C', 'tempf': '°F'}.get(kind, kind), x, y0 + r * .71)
def small(d, name, kind, crop, dial, numerals, sub_x, r, words_y, cap=15):
    for m in range(60):  # one mark a second, a short one half way: what is left of the combs at this size
        if m % 5: d.notch(m * 6, 1, 6)
        if d.corner: d.notch(m * 6 + 3, 1, 3)  # on the round dial they only look like noise
    for m in range(5, 61, 5): x, y = d.edge(m * 6, 5.5 if d.corner else 6.5); d.off_marks(x, y, len(str(m)) * 4 + 1); d.put(str(m), x, y, clear=1)
    ring = 11.5 if d.corner else 12.5
    d.path(0, 360, ring, 1.1)
    if dial == '12': hour_marks(d, ring, 3.6 if name != 'flint_peek' else 2.6, 3)
    else:
        for q in range(1, 24, 2):
            if q * 15 not in (90, 270): d.bar(q * 15, ring - .5, ring + 5, 3.4)
    for h, x, y in numerals:
        if gone(h, dial): continue
        d.text(numeral(h, dial), *seat(d, dial, x * side(dial), y * side(dial), 3), BLACK, cap, track=-.3, **(dict(sx=1.05) if ZERO and h == 24 else dict(sx=.9)))
    for s in (-1, 1): small_sub(d, s * sub_x, 0, r, kind if s > 0 else 'seconds', words_y)
    if name != 'flint_peek': big_sub(d, name)
    if WORDS and words_y: d.put(words(dial)[0], 0, words_y[0]); d.put('HOURS', 0, words_y[1]); d.put(words(dial)[1], 0, words_y[2])
    return d.save(name + dial, crop)
def flint(kind, crop=None, dial=''):
    return small(Mono(144, 168, 22), 'flint', kind, crop, dial, ((24, 0, -58), (2, 33, -58), (4, 47, -31), (8, 47, 31), (10, 33, 58), (12, 0, 58), (14, -33, 58), (16, -44, 31), (20, -43, -31), (22, -33, -58)), 32, 19, (-38, -30, 43))
def chalk(kind, crop=None, dial=''):
    return small(Mono(180, 180, None), 'chalk', kind, crop, dial, ((24, 0, -60), (2, 31, -53), (4, 56, -32), (8, 56, 32), (10, 31, 53), (12, 0, 60), (14, -31, 53), (16, -53, 32), (20, -52, -32), (22, -31, -53)), 40, 22, (-40, -32, 39))

# ---- Timeline Quick View: the system covers the bottom of the screen. The dial then takes the shape of what is left, as it
# follows the screen on Time 2: full width, and on Round 2 the arc of the glass on top. Only the words give way.
class Dome(Dial):
    """The free part of a round screen: its circle cut by a straight line, with rounded corners."""
    def __init__(self, R, H, corner): super().__init__(2 * R, H, corner); self.R = R
    def edge(self, a, inset):
        t = math.radians(a); sx, sy = math.sin(t), -math.cos(t); c = max(4, self.corner - inset)
        r, h, cy = self.R - inset - c, self.H / 2 - inset - c, self.R - self.H / 2  # the shape is everything within c of circle r cut at h
        px = math.sqrt(max(0, r * r - (h - cy) ** 2))
        def out(x, y):
            x = abs(x)
            if y > h and x <= px: return y - h
            l = math.hypot(x, y - cy)
            if l <= r: return 0
            qx, qy = x * r / l, cy + (y - cy) * r / l
            return l - r if qy <= h else math.hypot(x - px, y - h)
        lo, hi = 0, 300
        for _ in range(30):
            m = (lo + hi) / 2
            if out(sx * m, sy * m) < c: lo = m
            else: hi = m
        return sx * lo, sy * lo
    def mask(self):
        m = Image.new('L', (self.W * S, self.H * S), 0)
        ImageDraw.Draw(m).polygon([self.P(*self.edge(a / 4, 0)) for a in range(1440)], fill=255)
        return m
    def turn(self, a):
        (x0, y0), (x1, y1) = self.edge(a - 1, 0), self.edge(a + 1, 0)
        return math.degrees(math.atan2(y1 - y0, x1 - x0))
def place(numerals, h, dial):
    """Where numeral h goes. The dome is not the same above and below, so with noon on top the numerals change seats with the
    one across the centre."""
    if dial == 'noon': h = (h + 12) % 24 or 24
    return next((x, y) for n, x, y in numerals if n == h)
def peek(d, name, kind, crop, dial, numerals, cap, sub_x, sub_y, r):
    for h, _, _ in numerals:
        d.text(numeral(h, dial), *seat(d, dial, *place(numerals, h, dial), 5), BLACK, cap, track=-.6, **(OPEN if ZERO and h == 24 else dict(sx=NARROW)))
    d.subdial(-sub_x, sub_y, r, ('60', '20', '40'), 6.4, 12)
    if kind == 'minutes': d.subdial(sub_x, sub_y, r, ('30', '10', '20'), 6.4, 30)
    elif kind == 'date': d.circle(sub_x, sub_y, r, 1.3)
    else: d.gauge(sub_x, sub_y, r, kind, 6.4)
    return d.save(name + dial, crop)
def gabbro_peek(kind, crop=None, dial=''):
    d = Dome(130, 162, 34)
    scales(d, (3, 7.4), 15, 9.6, 21.6, 4.6, 26, dial, 3.2)
    for s in (-1, 1): d.bar(s * 90, 22, 29, 6)
    return peek(d, 'gabbro_peek', kind, crop, dial, ((24, 0, -47.5), (2, 29, -41), (4, 57, -27), (8, 85, 37), (10, 37, 48), (12, 0, 48), (14, -37, 48), (16, -82, 37), (20, -52, -26), (22, -28 if dial == '12' else -30, -41)), 17, 59, 8, 22)
def emery_peek(kind, crop=None, dial=''):
    d = Dial(200, 170, corner=34)
    scales(d, (2.2, 6.4), 14, 9, 20.6, 4.6, 26, dial, 3.2)
    for s in (-1, 1): d.line((s * 78.5, 0), (s * 73, 0), 6)
    return peek(d, 'emery_peek', kind, crop, dial, ((24, 0, -53), (2, 36, -53), (4, 66, -30), (8, 66, 30), (10, 36, 53), (12, 0, 53), (14, -36, 53), (16, -64, 30), (20, -63, -30), (22, -36, -53)), 17.5, 40, 0, 20.5)

def flint_peek(kind, crop=None, dial=''):
    return small(Mono(144, 117, 22), 'flint_peek', kind, crop, dial, ((24, 0, -38), (2, 27, -38), (4, 49, -20), (8, 49, 20), (10, 27, 38), (12, 0, 38), (14, -27, 38), (16, -47, 20), (20, -45, -20), (22, -27, -38)), 30, 13, None, cap=12)
# ---- The optional third subdial, between the centre and the date window, in place of the words there. Centre below the middle,
# radius and half the side of its patch; LOW in main.c.
LOW = {'gabbro': (46, 25, 27), 'emery': (39, 24, 26), 'flint': (28, 17, 19), 'chalk': (29, 18, 20)}
SIZES = {'gabbro': (260, 260), 'emery': (200, 228), 'flint': (144, 168), 'chalk': (180, 180)}
def low(name, kind, crop=True):
    (W, H), (y, r, half) = SIZES[name], LOW[name]
    if name in ('flint', 'chalk'): d = Mono(W, H, None); small_sub(d, 0, y, r, kind)
    else:
        d = Dial(W, H); cap = 7.6 if name == 'gabbro' else 7
        if kind == 'minutes': d.subdial(0, y, r, ('30', '10', '20'), cap, 30)
        elif kind == 'date': d.circle(0, y, r, 1.3)
        else: d.gauge(0, y, r, kind, cap)
    return d.save('low_peek', (W // 2 - half, H // 2 + y - half, 2 * half, 2 * half) if crop else (0, 0, W, H))

# In full size: centre below the middle and radius, the mark under it as beside the other two, and its patch (x, y, w, h on the
# screen), which holds everything down to the ring. BIG_* in main.c.
BIGS = {'gabbro': (56, 28, (90, 97), 7, (98, 156, 64, 82)), 'emery': (55, 26.5, (85.5, 91), 6, (72, 140, 56, 69)),
        'flint': (45, 19, (66.5, 70.5), 4, (50, 107, 44, 51)), 'chalk': (41, 19, (67, 73), 4, (68, 110, 44, 60))}
def big_sub(d, name):
    if not BIG: return
    y, r, (m0, m1), wd, _ = BIGS[name]; d.line((0, m0), (0, m1), wd)
    if name in ('flint', 'chalk'): return small_sub(d, 0, y, r, BIG)
    cap = 7.4 if name == 'emery' else 8
    if BIG == 'minutes': d.subdial(0, y, r, ('30', '10', '20'), cap, 30)
    elif BIG == 'date': d.circle(0, y, r, 1.3)
    else: d.gauge(0, y, r, BIG, cap)

if 'peek' in sys.argv:  # only a look at the new drawings
    gabbro_peek('battery'); emery_peek('battery'); flint_peek('battery'); gabbro_peek('battery', dial='noon'); sys.exit()
ZEROS = {'chalk': ((70, 18, 40, 24), (70, 138, 40, 24)), 'flint': ((52, 14, 40, 24), (52, 130, 40, 24)), 'emery': ((78, 22, 44, 28), (78, 179, 44, 28)), 'gabbro': ((108, 27, 44, 28), (108, 205, 44, 28))}
SPANS = {}
def levels(b): return [n for v in b for n in (v >> 4, v & 15)]
for f, name in ((flint, 'flint'), (chalk, 'chalk'), (gabbro, 'gabbro'), (emery, 'emery')):
    (W, H), (y0, r, half) = SIZES[name], LOW[name]
    WORDS = False
    for dial in ('', '12', 'noon'):
        a = levels(f('minutes', (0, 0, W, H), dial))
        for i, v in enumerate(a):
            assert v in (0, 4, 5, 6) or math.hypot(i % W + .5 - W / 2, i // W + .5 - H / 2 - y0) > r + 1.5, ('the third subdial touches other print', name, dial, i % W, i // W)
    WORDS = True
    open(os.path.join(ROOT, 'resources/data', f'low_{name}.bin'), 'wb').write(b''.join(low(name, k) for k in KINDS))
for f, name in ((flint, 'flint'), (chalk, 'chalk'), (gabbro, 'gabbro'), (emery, 'emery')):
    # Only pixels that change on some dial or with some reading are copied; 15 leaves the dial's own, such as its other numerals
    (W, H), (px, py, pw, ph) = SIZES[name], BIGS[name][4]; WORDS = False; new = {}; change = set()
    for dial in ('', '12', 'noon'):
        base = levels(f(KINDS[0], (0, 0, W, H), dial))
        for kind in KINDS if dial == '' else KINDS[:1]:
            BIG = kind; new[dial, kind] = a = levels(f(KINDS[0], (0, 0, W, H), dial)); BIG = None
            change |= {i for i in range(W * H) if a[i] != base[i]}
        if dial == 'noon':
            ZERO = True; a = levels(f(KINDS[0], (0, 0, W, H), dial)); ZERO = False; change |= {i for i in range(W * H) if a[i] != base[i]}
    WORDS = True
    for i in change:
        assert px <= i % W < px + pw and py <= i // W < py + ph, ('the patch is too small', name, i % W, i // W)
        assert len({new[dial, KINDS[0]][i] for dial in ('', '12', 'noon')}) == 1, ('one patch must fit every dial', name, i % W, i // W)
    open(os.path.join(ROOT, 'resources/data', f'big_{name}.bin'), 'wb').write(b''.join(
        pack([new['', k][y * W + x] if y * W + x in change else 15 for y in range(py, py + ph) for x in range(px, px + pw)]) for k in KINDS))
if 'low' in sys.argv and len(sys.argv) > 3:  # low big: the full size on all three dials
    WORDS = False; BIG = 'steps'; col = [(255, 85, 0), (170, 85, 0), (85, 0, 0), (0, 0, 0)] + [(0, 0, 0)] * 3; sheet = Image.new('RGB', (1610, 1450), 'gray'); x = 0
    for f, name in ((emery, 'emery'), (gabbro, 'gabbro'), (flint, 'flint'), (chalk, 'chalk')):
        for q, dial in enumerate(('12', '', 'noon')):
            W, H = SIZES[name]; im = Image.new('RGB', (W, H)); im.putdata([col[v] for v in levels(f('battery', (0, 0, W, H), dial))]); sheet.paste(im.resize((W * 2, H * 2), 0), (x, q * 480))
        x += W * 2 + 10
    sheet.save(sys.argv[1] + '/big.png'); sys.exit()
if 'low' in sys.argv:  # a look at the 12-hour dial with the third subdial
    WORDS = False; col = [(255, 85, 0), (170, 85, 0), (85, 0, 0), (0, 0, 0)] + [(0, 0, 0)] * 3; sheet = Image.new('RGB', (1180 * 2, 540), 'gray'); x = 0
    for f, name in ((gabbro, 'gabbro'), (emery, 'emery'), (chalk, 'chalk'), (flint, 'flint')):
        a = levels(f('battery', (0, 0, *SIZES[name]), '12')); b = levels(low(name, 'steps', False)); W, H = SIZES[name]
        for q, px in enumerate((a, [max(u, v) if u < 4 else u for u, v in zip(a, b)])):
            im = Image.new('RGB', (W, H)); im.putdata([col[v] for v in px]); z = 1 + (q == 1); im = im.resize((W * z, H * z), 0)
            if q: sheet.paste(im, (x, 0)); x += W * z + 10
    sheet.save(sys.argv[1] + '/low.png'); WORDS = True; x = 0; sheet = Image.new('RGB', (1230, 330), 'gray')
    for f, W, H in ((gabbro_peek, 260, 162), (emery_peek, 200, 170), (flint_peek, 144, 117)):
        im = Image.new('RGB', (W, H)); im.putdata([col[v] for v in levels(f('battery', (0, 0, W, H), '12'))]); sheet.paste(im.resize((W * 2, H * 2), 0), (x, 0)); x += W * 2 + 10
    sheet.save(sys.argv[1] + '/low2.png'); sys.exit()
for f, name, crop in ((flint, 'flint', (83, 63, 42, 42)), (chalk, 'chalk', (106, 66, 48, 48)), (gabbro, 'gabbro', (154, 97, 68, 68)), (emery, 'emery', (114, 85, 58, 58))):  # SUB_* in main.c
    for dial in ('', '12', 'noon'):
        f(KINDS[0], dial=dial)
        assert f(KINDS[0], crop) == f(KINDS[0], crop, dial), 'the subdial patches must fit every dial'
    # the 0 for the dial with midnight on top, then for the one with noon on top: ZERO_* in main.c, zp in the settings
    # the words can be switched off: the watch paints these rows in the dial colour. They hold nothing but words on all three dials
    W, H = {'gabbro': (260, 260), 'emery': (200, 228), 'flint': (144, 168), 'chalk': (180, 180)}[name]
    pairs = []
    for dial in ('', '12', 'noon'):
        a = f(KINDS[0], (0, 0, W, H), dial); WORDS = False; b = f(KINDS[0], (0, 0, W, H), dial); WORDS = True
        pairs.append([[n for v in q for n in (v >> 4, v & 15)] for q in (a, b)])
    SPANS[name] = []
    for y in range(H):
        xs = [x for a, b in pairs for x in range(W) if a[y * W + x] != b[y * W + x]]
        busy = {x for a, b in pairs for x in range(W) if b[y * W + x]}
        assert not busy & set(xs), ('words touch other print', name, y)
        run = []
        for x in sorted(set(xs)):  # one run per row, or more if something else is printed in between
            if run and any(q in busy for q in range(run[-1], x)): SPANS[name].append((y, run[0], run[-1] + 1)); run = []
            run.append(x)
        if run: SPANS[name].append((y, run[0], run[-1] + 1))
    zero = []
    for dial, (x, y, w, h) in zip(('', 'noon'), ZEROS[name]):
        whole = {'gabbro': (0, 0, 260, 260), 'emery': (0, 0, 200, 228), 'flint': (0, 0, 144, 168), 'chalk': (0, 0, 180, 180)}[name]
        old = f(KINDS[0], whole, dial); ZERO = True; new = f(KINDS[0], whole, dial); z = f(KINDS[0], (x, y, w, h), dial); ZERO = False
        old = bytearray(old)
        for r in range(h): a = ((y + r) * whole[2] + x) // 2; old[a:a + w // 2] = z[r * w // 2:(r + 1) * w // 2]
        assert old == new, 'the patch must cover the whole numeral'
        zero.append(z)
    open(os.path.join(ROOT, 'resources/data', f'zero_{name}.bin'), 'wb').write(b''.join(zero))
    open(os.path.join(ROOT, 'resources/data', f'subs_{name}.bin'), 'wb').write(b''.join(f(k, crop) for k in KINDS))
# The dials for Timeline Quick View: PEEK holds the three of them, PEEKSUBS the subdials, PEEKZERO the 0 as above. PEEK in main.c
for f, name, (W, H), (cx, cy, q, half), zeros in ((gabbro_peek, 'gabbro', (260, 162), (189, 89, 23.25, 24), ((108, 20, 44, 28), (108, 115, 44, 28))),
                                                  (emery_peek, 'emery', (200, 170), (140, 85, 21.75, 22), ((78, 18, 44, 28), (78, 124, 44, 28))),
                                                  (flint_peek, 'flint', (144, 117), (102, 58.5, 14, 14), ((52, 9, 40, 24), (52, 85, 40, 24)))):
    whole = (0, 0, W, H); crop = (cx - half, int(cy - half), 2 * half, 2 * half)
    dials = [f(KINDS[0], whole, dial) for dial in ('', '12', 'noon')]
    subs = [f(k, crop) for k in KINDS]
    for dial in ('12', 'noon'):  # only the round part is copied on the watch
        other = f(KINDS[0], crop, dial)
        for i in range(4 * half * half):
            x, y = i % (2 * half) + .5 + crop[0] - cx, i // (2 * half) + .5 + crop[1] - cy
            assert math.hypot(x, y) > q or (other[i // 2] ^ subs[0][i // 2]) >> (4 if i % 2 == 0 else 0) & 15 == 0, 'the subdial patches must fit every dial'
    patches = []
    for dial, (x, y, w, h) in zip(('', 'noon'), zeros):
        ZERO = True; new = f(KINDS[0], whole, dial); z = f(KINDS[0], (x, y, w, h), dial); ZERO = False
        old = bytearray(f(KINDS[0], whole, dial))
        for r in range(h): a = ((y + r) * W + x) // 2; old[a:a + w // 2] = z[r * w // 2:(r + 1) * w // 2]
        assert old == new, 'the patch must cover the whole numeral'
        patches.append(z)
    for what, data in (('peek', dials), ('peeksubs', subs), ('peekzero', patches)):
        open(os.path.join(ROOT, 'resources/data', f'{what}_{name}.bin'), 'wb').write(b''.join(data))
import json
# Room for the wearer's own words above and below the centre: x, y, w, h (w a multiple of 4). The settings page draws them
# and sends the pixels, WORDS_* in main.c.
BOXES = {'emery': ((48, 48, 104, 36), (28, 164, 144, 18)), 'gabbro': ((74, 60, 112, 38), (68, 172, 124, 15)),
         'flint': ((40, 36, 64, 26), (24, 122, 96, 13)), 'chalk': ((48, 45, 84, 24), (48, 123, 84, 13))}
PIX = {'B': 'XXX. X..X XXX. X..X XXX.', 'C': '.XXX X... X... X... .XXX', 'G': '.XXX X... X.XX X..X .XXX', 'I': 'X X X X X', 'J': '..X ..X ..X X.X .X.',
       'K': 'X..X X.X. XX.. X.X. X..X', 'M': 'X...X XX.XX X.X.X X...X X...X', 'P': 'XXX. X..X XXX. X... X...', 'Q': '.XX. X..X X..X X.X. .X.X',
       'X': 'X.X X.X .X. X.X X.X', 'Z': 'XXXX ...X .XX. X... XXXX', '7': 'XXX ..X .X. .X. .X.', '9': 'XXX X.X XXX ..X XXX', '.': '. . . . X', ',': '.. .. .. .X X.',
       ':': '. X . X .', ';': '.. .X .. .X X.', '!': 'X X X . X', '?': 'XX. ..X .X. ... .X.', "'": 'X X . . .', '"': 'X.X X.X ... ... ...', '/': '..X ..X .X. X.. X..',
       '+': '... .X. XXX .X. ...', '=': '... XXX ... XXX ...', '&': '.X.. X.X. .X.. X.X. .X.X', '#': '.X.X. XXXXX .X.X. XXXXX .X.X.', '(': '.X X. X. X. .X', ')': 'X. .X .X .X X.',
       '*': 'X.X .X. X.X ... ...', '@': '.XXX. X...X X.XXX X.... .XXX.', '♥': '.X.X. XXXXX XXXXX .XXX. ..X..', '★': '..X.. XXXXX .XXX. .XXX. .X.X.'}
PIX = {**{c: g for c, g in GLYPHS.items() if len(c) == 1 and c not in 'kC'}, **PIX}
json.dump({'spans': SPANS, 'boxes': BOXES, 'pix': PIX}, open(os.path.join(ROOT, 'tools/words.json'), 'w'))
with open(os.path.join(ROOT, 'src/c/words.h'), 'w') as h:
    h.write('// Made by tools/bake.py: the rows the words on the dial take, as {y, from x, to x}, and the room for the wearer\'s own.\n#pragma once\n#include <stdint.h>\n')
    for i, (name, test) in enumerate((('gabbro', 'defined(PBL_PLATFORM_GABBRO)'), ('emery', 'defined(PBL_PLATFORM_EMERY)'), ('chalk', 'defined(PBL_PLATFORM_CHALK)'), ('flint', ''))):
        h.write(('#if ' if i == 0 else '#elif ' if test else '#else') + test + '\nstatic const uint8_t WORDS[][3] = {' + ', '.join('{%d, %d, %d}' % s for s in SPANS[name]) + '};\nstatic const uint8_t WORDS_BOX[2][4] = {' + ', '.join('{%d, %d, %d, %d}' % b for b in BOXES[name]) + '};\n#define WORDS_BYTES %d\n' % sum(b[2] * b[3] // 4 for b in BOXES[name]))
    h.write('#endif\n')
