"""Takes the outlines of the dial's lettering for the settings page, which draws the wearer's own words with them.
Only needed again for other characters: uv run --with fonttools tools/make_glyphs.py"""
import json, os, unicodedata
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.transformPen import TransformPen
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
CHARS = ('ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,:;!?\'’"“”&/+-–=#()*%@°♥★' 'ÀÁÂÃÄÅĀĂĄÆÇĆČĎĐÈÉÊËĒĖĘĚĞĢÌÍÎÏĪĮİĶĹĻĽŁŃŅŇÑÒÓÔÕÖØŌŐŒŔŘŚŞŠȘŤȚÙÚÛÜŪŮŰŲÝŸŹŻŽÞ')
f = TTFont(R + '/fonts-src/ShipporiMinchoB1-ExtraBold.ttf'); m = f.getBestCmap(); g = f.getGlyphSet(); k = 500 / f['head'].unitsPerEm
def path(c, dx=0, dy=0, flip=1):
    p = SVGPathPen(g, lambda v: str(round(v))); g[m[ord(c)]].draw(TransformPen(p, (k * flip, 0, 0, -k, dx * k, -dy * k))); return p.getCommands()
def poly(pts, dx): return 'M' + 'L'.join(f'{round((x + dx) * k)} {round(-y * k)}' for x, y in pts) + 'Z'
def bounds(c): b = BoundsPen(g); g[m[ord(c)]].draw(b); return b.bounds
# The font only knows western accents. The others are put together: base letter plus mark, centred over it.
CARON = [(-170, 950), (-75, 950), (0, 872), (75, 950), (170, 950), (45, 796), (-45, 796)]
BREVE = [(-160, 940), (-100, 940), (-75, 890), (0, 868), (75, 890), (100, 940), (160, 940), (120, 840), (0, 796), (-120, 840)]
DOT = [(-65, 865), (-46, 911), (0, 930), (46, 911), (65, 865), (46, 819), (0, 800), (-46, 819)]
def mark(n, x0, x1):
    c = (x0 + x1) / 2
    if n == 0x30C: return poly(CARON, c)
    if n == 0x306: return poly(BREVE, c)
    if n == 0x307: return poly(DOT, c)
    if n == 0x30B: return path('´', c - 400) + path('´', c - 200)
    if n in (0x327, 0x326): return path('¸', c - 325)
    if n == 0x328: return path('¸', x1 + 250, flip=-1)  # ogonek, at the right foot
    s = {0x301: '´', 0x304: '¯', 0x308: '¨', 0x30A: '˚'}[n]; b = bounds(s); return path(s, c - (b[0] + b[2]) / 2)
out = {}
for c in CHARS:
    if ord(c) in m: out[c] = [round(g[m[ord(c)]].width * k, 1), path(c)]
for c in CHARS:
    if c in out: continue
    if c in 'ŁĐ':
        q = 'L' if c == 'Ł' else 'D'; extra = poly([(60, 270), (430, 480), (430, 560), (60, 350)], 0) if c == 'Ł' else poly([(-10, 335), (420, 335), (420, 405), (-10, 405)], 0)
    elif c == 'Ľ': q, extra = 'L', path("'", 420)
    else: q, n = unicodedata.normalize('NFD', c); b = bounds(q); extra = mark(ord(n), b[0], b[2])
    out[c] = [out[q][0], extra, q]
json.dump(out, open(R + '/tools/glyphs.json', 'w'), ensure_ascii=False, separators=(',', ':'))
print(len(out), 'glyphs, missing:', [c for c in CHARS if c not in out])
