"""Script of the film: one loop is one day, so the hour hand makes exactly one turn. Shared by capture.py and make_media.py.

Every three hours the clock slows down and the minute hand's last turn wipes the dial into its next colour."""
FRAME_MS, MOVE, HOLD = 40, 42, (13, 17)  # frames of a move; frames held before and after the second ticks
# (hour, name, dial): the colours follow the light of the day
STOPS = [(20, 'Orange', 'FF5500'), (23, 'Black', '000000'), (2, 'Navy', '000055'), (5, 'Blue', '0055AA'),
         (8, 'Yellow', 'FFAA00'), (11, 'Ivory', 'FFFFAA'), (14, 'Racing green', '005500'), (17, 'Red', 'AA0000')]
MINUTE, SEC, DAY = 8, 36, 24

def _ease():
    v = [((i + .5) / MOVE) ** .7 * (1 - (i + .5) / MOVE) ** 1.6 for i in range(MOVE)]
    out, acc = [], 0
    for x in v: acc += x; out.append(acc / sum(v))
    return out

def stamp(seg, minutes, sec):
    """HHMMSSDD for `minutes` after stop `seg`."""
    m = STOPS[0][0] * 60 + MINUTE + (seg % 8) * 180 + minutes
    return (m // 60 % 24) * 1000000 + m % 60 * 10000 + sec * 100 + DAY + m // 1440

def shots():
    """Per film frame: (old shot, new shot or None, minute-hand sweep in degrees, seg). A shot is (dial, stamp, level, sub)."""
    out = []
    for seg in range(8):
        dial, level = STOPS[seg][2], 88 - 2 * seg
        nxt, nlevel = STOPS[(seg + 1) % 8][2], 88 - 2 * ((seg + 1) % 8)
        for k, n in enumerate(HOLD): out += [((dial, stamp(seg, 0, SEC + k), level, 0), None, 0, seg)] * n
        for p in _ease():
            m = round(180 * p)
            old = (dial, stamp(seg, m, SEC + 1), level, 0)
            # the new dial is already that of the next stop, date included
            new = (nxt, stamp(seg + 1, 0, SEC) if m == 180 else
                   stamp(seg, m, SEC) - (1 if seg == 7 else 0), nlevel, 0) if m > 120 else None
            out.append((old, new, (m - 120) * 6 if new else 0, seg))
    return out

# The store's animated picture: the clock stands still and the minute hand wipes in the next colour with one turn, as on the watch.
WIPE = [round(360 * (2 * p * p if p < .5 else 1 - 2 * (1 - p) ** 2)) for p in (i / 24 for i in range(1, 24))]  # 50 ms each
def _wipe(dial, sec, sweep): return (dial, 20080000 + sec * 100 + DAY, 80, 0, 0, 0, 1, 0, 7, 1, sweep)
def wipes(colours):
    """Per frame: (old shot, new shot or None, sweep in degrees, ms)."""
    out = []
    for i, c in enumerate(colours):
        new = colours[(i + 1) % len(colours)]
        out += [(_wipe(c, SEC, 0), None, 0, 500), (_wipe(c, SEC + 1, 0), None, 0, 700)]
        out += [(_wipe(c, SEC + 1, a), _wipe(new, SEC, a), a, 50) for a in WIPE]
    return out
# pictures for the store: (file, dial, HHMMSSDD, level, right dial[, left dial, its level, long hand, hours, bottom dial, date window,
# lead of the minute hand, words])
STILLS = [('orange', 'FF5500', 20083624, 88, 0), ('navy', '000055', 10083624, 68, 7, 3, 35, 2, 1, 7), ('ivory', 'FFFFAA', 15083624, 88, 0, 0, 0, 1, 0, 7),
          ('racing_green', '005500', 10083624, 62, 9, 1, 88, 1, 1, 3, 0), ('black', '000000', 20083624, 14, 4)]
OLDER = [('1_orange', 'FF5500', 20083624, 88, 0), ('2_navy', '000055', 10083624, 88, 0, 0, 0, 1, 1, 7), ('3_ivory_noon', 'FFFFAA', 10083624, 88, 0, 0, 0, 1, 2, 7),
         ('4_green_12h', '005500', 10083624, 88, 0, 0, 0, 1, 1, 6, 0), ('5_black_no_words', '000000', 20083624, 88, 0, 0, 0, 1, 0, 0, 1, 0, 17)]

def wanted(what):
    if what == 'stills': return [s[1:] for s in STILLS]
    if what == 'older': return [s[1:] for s in OLDER]
    if what in ('gif', 'gif2'): return list(dict.fromkeys(s for f in wipes(['FF5500', '000055'] if what == 'gif2' else [c for _, _, c in STOPS]) for s in f[:2] if s))
    seen = {}
    for a, b, _, _ in shots():
        seen[a] = 1
        if b: seen[b] = 1
    return list(seen)

def path(platform, shot): return 'capture/%s/%s_%08d_%s.png' % (platform, shot[0], shot[1], '_'.join(str(v) for v in shot[2:]))
