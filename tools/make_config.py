"""Packs the baked dials (2 bits per pixel) into config.html for the live preview."""
import base64, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
def art(name):
    b = open(f'{R}/resources/data/{name}.bin', 'rb').read()
    px = [n for v in b for n in (v >> 4, v & 15)]
    px = [0 if n > 3 else n for n in px]  # the page rounds the corners itself
    return base64.b64encode(bytes(px[i] << 6 | px[i + 1] << 4 | px[i + 2] << 2 | px[i + 3] for i in range(0, len(px), 4))).decode()
def mask(name):  # which pixels of the big bottom dial's patch are copied, the same for all ten readings
    b = open(f'{R}/resources/data/big_{name}.bin', 'rb').read(); b = b[:len(b) // 10]
    px = [n != 15 for v in b for n in (v >> 4, v & 15)]
    return base64.b64encode(bytes(px[i] << 6 | px[i + 1] << 4 | px[i + 2] << 2 | px[i + 3] for i in range(0, len(px), 4))).decode()
t = open(R + '/tools/config.template.html').read().replace('@@EMERY@@', art('dial_emery')).replace('@@GABBRO@@', art('dial_gabbro'))
t = t.replace('@@EMERYNOON@@', art('dial_emerynoon')).replace('@@GABBRONOON@@', art('dial_gabbronoon'))
t = t.replace('@@EMERY_ZERO@@', art('zero_emery')).replace('@@GABBRO_ZERO@@', art('zero_gabbro'))
t = t.replace('@@EMERY12@@', art('dial_emery12')).replace('@@GABBRO12@@', art('dial_gabbro12'))
t = t.replace('@@EMERY_SUBS@@', art('subs_emery')).replace('@@GABBRO_SUBS@@', art('subs_gabbro'))
for name in ('flint', 'chalk'):
    for kind in ('12', 'noon', ''): t = t.replace(f'@@{(name + kind).upper()}@@', art(f'dial_{name}{kind}'))
    t = t.replace(f'@@{name.upper()}_ZERO@@', art(f'zero_{name}')).replace(f'@@{name.upper()}_SUBS@@', art(f'subs_{name}'))
import json
def js(v): return json.dumps(v, separators=(',', ':'), ensure_ascii=False)
W = json.load(open(R + '/tools/words.json'))
for name in W['spans']: t = t.replace(f'"@@{name.upper()}_WORDS@@"', js(W['spans'][name]) + ',box:' + js(W['boxes'][name]))
t = t.replace('"@@PIX@@"', js(W['pix'])).replace('"@@GLYPHS@@"', js(json.load(open(R + '/tools/glyphs.json'))))
for name in ('emery', 'gabbro', 'flint', 'chalk'): t = t.replace(f'@@{name.upper()}_LOW@@', art(f'low_{name}')).replace(f'@@{name.upper()}_BIG@@', art(f'big_{name}')).replace(f'@@{name.upper()}_BIGMASK@@', mask(name))
assert '@@' not in t
open(R + '/config.html', 'w').write(t); print('config.html', len(t))
