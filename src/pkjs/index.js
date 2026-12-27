// One Turn a Day PKJS: keeps the settings on the phone, reads the value for the right subdial and sends both to the watch.
var DEFAULTS = { dial: '#FF5500', ink: 0, date: 1, secs: 1, chrono: 1, step: 0, sub: 0, light: 2, rot: 0, rotset: 1023, hours: 0, left: 0, lamp: 1 };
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
// one slot per small dial: 0 right, 1 left
function slot() { return { kind: 0, reading: null, subscription: null, problem: '' }; }
var slots = [slot(), slot()];
// what a small dial shows; the left one counts from 1, as 0 stands for the seconds
function wanted(side) { var s = settings(); return side ? +s.left - 1 : +s.sub; }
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
  var m = { S_DIAL: isNaN(c) ? 0xFF5500 : c, S_INK: +s.ink, S_DATE: +s.date, S_SECS: +s.secs, S_CHRONO: +s.chrono, S_STEP: +s.step, S_SUB: onWatch(+s.sub), S_LIGHT: +s.light, S_ROT: +s.rot, S_ROTSET: +s.rotset, S_HOURS: +s.hours, S_LAMP: +s.lamp, S_LEFT: +s.left ? onWatch(+s.left - 1) + 1 : 0 };
  slots.forEach(function (o, side) {
    var r = o.reading, k = side ? 'L_' : 'P_';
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
    else if (!ok && (tries || 0) < 2) setTimeout(function () { push((tries || 0) + 1); }, 1000);
    else if (!ok) log('not delivered');
  }
  Pebble.sendAppMessage(toMessage(), function () { done(true); }, function () { done(false); });
}

Pebble.addEventListener('configmessage', function (e) {
  var m = e.data || {}, s, k;
  if (m.type === 'get') e.respond({ settings: settings(), platform: platform(), fahrenheit: onWatch(7) === 8 });
  else if (m.type === 'set') {
    s = settings();
    for (k in m.settings) if (k in DEFAULTS) s[k] = m.settings[k];
    localStorage.setItem(STORE, JSON.stringify(s));
    subscribe();
    push(0);
    e.respond({ ok: true });
  } else if (m.type === 'status') {
    var o = slots[m.side ? 1 : 0], r = o.reading;
    e.respond({ problem: o.problem, ready: !!r, shown: (r && r.shown) || '', fahrenheit: onWatch(7) === 8, val: r && !r.starts ? r.val : -1, event: r && r.starts ? nextEvent(r.starts) : 0 });
  } else e.respond({ error: 'unknown' });
});
Pebble.addEventListener('ready', function () { subscribe(); push(0); });
Pebble.addEventListener('appmessage', function (e) { if (e.payload && e.payload.HELLO !== undefined) { subscribe(); push(0); } });
