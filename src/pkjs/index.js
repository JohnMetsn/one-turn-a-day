// One Turn a Day PKJS: keeps the settings on the phone, reads the value for the right subdial and sends both to the watch.
var DEFAULTS = { dial: '#FF5500', ink: 0, date: 1, secs: 1, chrono: 1, step: 0, sub: 0, light: 2, rot: 0, rotset: 1023, hours: 0, left: 0, lamp: 1, zero: 0, top: 0, bottom: 0, toptext: '', bottomtext: '', low: 0, more: '' };
var STORE = 'oneturn.settings';
// readings the phone provides, by S_SUB (0 watch battery, 5 minutes, 6 date and 8 steps need no phone)
var SOURCES = {
  1: { category: 'phone', item: 'phone_state', property: 'battery_level' },
  2: { category: 'weather', item: 'location', property: 'precipitation' },
  3: { category: 'weather', item: 'location', property: 'uv_index' },
  4: { category: 'calendar', item: 'event' },
  7: { category: 'weather', item: 'location', property: 'temperature' }
};
var MAX_AGE = 3 * 3600 * 1000;

function log(m) { console.log('[OneTurn] ' + m); }
function settings() {
  var s = {}, k, saved;
  for (k in DEFAULTS) s[k] = DEFAULTS[k];
  try { saved = JSON.parse(localStorage.getItem(STORE) || '{}'); for (k in saved) if (k in DEFAULTS) s[k] = saved[k]; } catch (e) {}
  return s;
}
function platform() {
  try { return Pebble.getActiveWatchInfo().platform; } catch (e) { return ''; }
}

// ---------------------------------------------------------------- readings
// one slot per small dial: 0 right, 1 left, 2 below the centre
function slot() { return { kind: 0, reading: null, subscription: null, problem: '' }; }
var slots = [slot(), slot(), slot()];
// what a small dial shows; the left and the bottom one count from 1, as 0 stands for the seconds or for no dial
function wanted(side) { var s = settings(); return side === 2 ? +s.low - 1 : side ? +s.left - 1 : +s.sub; }
function nextEvent(starts) {
  var now = Date.now() / 1000, next = 0;
  starts.forEach(function (t) { if (t > now && (!next || t < next)) next = t; });
  return next;
}
function same(r) { return r && JSON.stringify([r.val, r.starts, r.unit]); }
function onData(o, kind, env) {
  if (kind !== o.kind) return;
  var list = (env && env.instances) || [], p, starts = [], was = same(o.reading);
  o.problem = '';
  if (kind === 4) {
    list.forEach(function (i) {
      p = i.properties || {};
      if (p.all_day && p.all_day.boolean && p.all_day.boolean.value) return;
      if (p.starts_at && p.starts_at.timestamp) starts.push(p.starts_at.timestamp.value);
    });
    o.reading = { kind: kind, starts: starts, at: Date.now() };
  } else {
    p = list[0] && list[0].properties && list[0].properties[SOURCES[kind].property];
    var n = p && p.numericValue ? Math.round(p.numericValue.value) : -1;
    o.reading = { kind: kind, val: isNaN(n) ? -1 : n, at: Date.now() };
    if (kind === 7 && p && p.numericValue && !isNaN(n)) {
      // the gauge runs from -20 to 40 °C or from 0 to 100 °F, in the unit chosen in the Pebble app
      o.reading.unit = p.numericValue.unit === '°F' ? 'F' : 'C';
      localStorage.setItem('oneturn.unit', o.reading.unit);
      o.reading.shown = n + ' °' + o.reading.unit;
      o.reading.val = Math.max(0, o.reading.unit === 'F' ? n : n + 20);
    }
  }
  // battery: the watch asks every 10-30 minutes anyway, so it is only woken when the value has changed
  if (was !== same(o.reading)) push(0);
}
function subscribe() { slots.forEach(function (o, side) { subscribeOne(o, wanted(side)); }); }
function subscribeOne(o, kind) {
  var src = SOURCES[kind];
  if (kind === o.kind) return;
  if (o.subscription) { try { o.subscription.unsubscribe(); } catch (e) {} }
  o.subscription = null; o.reading = null; o.problem = ''; o.kind = kind;
  if (!src) return;
  if (typeof Pebble.subscribeToSource !== 'function') { o.problem = 'UNSUPPORTED'; return; }
  o.subscription = Pebble.subscribeToSource({
    category: src.category, item: src.item,
    properties: src.property ? [src.property] : ['starts_at', 'all_day'],
    onData: function (env) { onData(o, kind, env); },
    onError: function (err) {
      if (kind !== o.kind) return;
      o.problem = (err && err.code) || 'UNKNOWN';
      log(src.category + '/' + src.item + ': ' + o.problem);
    }
  });
}

// ---------------------------------------------------------------- watch
// the watch has one artwork per temperature unit: 7 is °C, 8 is °F, so steps (8 in the settings) are 9 there
function onWatch(kind) { return kind === 8 ? 9 : kind === 7 && localStorage.getItem('oneturn.unit') === 'F' ? 8 : kind; }
function toMessage() {
  var s = settings(), c = parseInt(String(s.dial).replace('#', ''), 16);
  var m = { S_DIAL: isNaN(c) ? 0xFF5500 : c, S_INK: +s.ink, S_DATE: +s.date, S_SECS: +s.secs, S_CHRONO: +s.chrono, S_STEP: +s.step, S_SUB: onWatch(+s.sub), S_LIGHT: +s.light, S_ROT: +s.rot, S_ROTSET: +s.rotset, S_HOURS: +s.hours, S_LAMP: +s.lamp, S_ZERO: +s.zero, S_WORDS: +s.top | +s.bottom << 4, S_LEFT: +s.left ? onWatch(+s.left - 1) + 1 : 0, S_LOW: +s.low ? onWatch(+s.low - 1) + 1 : 0 };
  m.S_MORE = [0, 1, 2, 3, 4, 5, 6, 7].map(function (i) { return parseInt(String(s.more).substr(i * 2, 2), 16) || 0; });
  slots.forEach(function (o, side) {
    var r = o.reading, k = ['P_', 'L_', 'B_'][side];
    if (!r || r.kind !== wanted(side) || Date.now() - r.at >= MAX_AGE) return;
    m[k + 'KIND'] = onWatch(r.kind);
    m[k + 'VAL'] = r.starts ? -1 : r.val;
    m[k + 'EVENT'] = r.starts ? nextEvent(r.starts) : 0;
  });
  return m;
}
// one message in flight; while it travels only the newest state is kept
var busy = false, next = null;
function push(tries) {
  if (busy) { next = true; return; }
  busy = true; next = null;
  function done(ok) {
    busy = false;
    if (next) push(0);
    else if (ok) sendWords(0);
    else if (!ok && (tries || 0) < 2) setTimeout(function () { push((tries || 0) + 1); }, 1000);
    else if (!ok) log('not delivered');
  }
  Pebble.sendAppMessage(toMessage(), function () { done(true); }, function () { done(false); });
}

// The wearer's own words as pixels, drawn by the settings page for every kind of screen. The watch says in HELLO which
// ones it has; it only gets others, in parts of 200 bytes.
var WORDS = 'oneturn.words2', PART = 200, onWatchId, part = 0, partOf = 0;
function wordBytes() {
  var s = settings(), p = platform(), all, raw, out = [], i;
  if (+s.top !== 2 && +s.bottom !== 2) return null;
  try { all = JSON.parse(localStorage.getItem(WORDS) || '{}'); } catch (e) { return null; }
  raw = all[p === 'emery' || p === 'gabbro' || p === 'chalk' ? p : 'small'];
  if (!raw) return null;
  for (i = 0; i < raw.length; i += 2) out.push(parseInt(raw.substr(i, 2), 16));
  return out;
}
function idOf(b) { var h = 7, i; for (i = 0; i < b.length; i++) h = (h * 31 + b[i]) | 0; return h || 1; }
function sendWords(tries) {
  if (busy || onWatchId === undefined) return;
  var b = wordBytes(), id = b && idOf(b);
  if (!b || id === onWatchId) return;
  if (partOf !== id) { partOf = id; part = 0; }
  busy = true;
  Pebble.sendAppMessage({ W_ID: id, W_PART: part, W_DATA: b.slice(part * PART, (part + 1) * PART) }, function () {
    busy = false; part++;
    if (part * PART >= b.length) { onWatchId = id; partOf = 0; log('words sent'); }
    if (next) push(0); else sendWords(0);
  }, function () {
    busy = false; partOf = 0;  // starts over
    if (next) push(0);
    else if (tries < 2) setTimeout(function () { sendWords(tries + 1); }, 1000);
    else log('words not delivered');
  });
}

Pebble.addEventListener('configmessage', function (e) {
  var m = e.data || {}, s, k;
  if (m.type === 'get') e.respond({ settings: settings(), platform: platform(), fahrenheit: onWatch(7) === 8 });
  else if (m.type === 'set') {
    s = settings();
    for (k in m.settings) if (k in DEFAULTS) s[k] = m.settings[k];
    localStorage.setItem(STORE, JSON.stringify(s));
    if (m.words) localStorage.setItem(WORDS, JSON.stringify(m.words));
    if (onWatchId === undefined) onWatchId = 0;
    subscribe();
    push(0);
    e.respond({ ok: true });
  } else if (m.type === 'status') {
    var o = slots[m.side] || slots[0], r = o.reading;
    e.respond({ problem: o.problem, ready: !!r, shown: (r && r.shown) || '', fahrenheit: onWatch(7) === 8, val: r && !r.starts ? r.val : -1, event: r && r.starts ? nextEvent(r.starts) : 0 });
  } else e.respond({ error: 'unknown' });
});
Pebble.addEventListener('ready', function () {
  subscribe(); push(0);
  // the watch may have said hello before this script ran
  setTimeout(function () { if (onWatchId === undefined) { onWatchId = 0; sendWords(0); } }, 5000);
});
Pebble.addEventListener('appmessage', function (e) { if (e.payload && e.payload.HELLO !== undefined) { onWatchId = e.payload.HELLO; partOf = 0; subscribe(); push(0); } });
