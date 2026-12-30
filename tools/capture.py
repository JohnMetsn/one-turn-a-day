#!/usr/bin/env python3
"""Takes the film frames and store pictures on an emulator, from the real watchface (raw palette, no watch frame).

  CAPTURE=1 ../../tools/pebble-local build && ../../tools/pebble-local install --emulator emery
  <pebble-tool venv>/bin/python tools/capture.py emery film|stills|older|gif|gif2
"""
import json, os, queue, sys, time, uuid
from PIL import Image
from libpebble2.communication import PebbleConnection
from libpebble2.services.appmessage import AppMessageService, Int32
from libpebble2.services.screenshot import Screenshot
from pebble_tool.sdk.emulator import ManagedEmulatorTransport
import film
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
pl, what = sys.argv[1:3]
os.makedirs('capture/' + pl, exist_ok=True)
key = json.load(open('build/js/message_keys.json')); app = uuid.UUID(json.load(open('package.json'))['pebble']['uuid'])
todo = [s for s in film.wanted(what) if not os.path.exists(film.path(pl, s))]
w = PebbleConnection(ManagedEmulatorTransport(pl)); w.connect(); w.run_async()
msg = AppMessageService(w); drawn = queue.Queue()
msg.register_handler('appmessage', lambda tid, u, d: drawn.put(d.get(key['P_KIND'])))
t0 = time.time()
for n, s in enumerate(todo):
    dial, stamp, level, sub, left, llevel, chrono, half, low, date, sweep, words = s + (0, 0, 1, 0, 0, 1, 0, 0)[len(s) - 4:]
    for attempt in range(4):
        msg.send_message(app, {key['P_EVENT']: Int32(stamp), key['P_VAL']: Int32(level), key['S_DIAL']: Int32(int(dial, 16)), key['S_SUB']: Int32(sub),
                               key['S_LEFT']: Int32(left), key['L_VAL']: Int32(llevel), key['S_CHRONO']: Int32(chrono), key['S_HOURS']: Int32(half), key['S_LOW']: Int32(low), key['S_DATE']: Int32(date), key['B_VAL']: Int32(sweep), key['S_WORDS']: Int32(words)})
        try:
            while drawn.get(timeout=3) != stamp: pass
            break
        except queue.Empty: print('retry', s)
    else: sys.exit('no answer from the watchface')
    rows = Screenshot(w).grab_image()
    Image.frombytes('RGB', (len(rows[0]) // 3, len(rows)), b''.join(bytes(r) for r in rows)).save(film.path(pl, s))
    if n % 100 == 0: print(pl, n, '/', len(todo), round(time.time() - t0, 1), 's', flush=True)
print(pl, what, 'done', len(todo), round(time.time() - t0, 1), 's', flush=True); os._exit(0)
