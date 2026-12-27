// One Turn a Day: a 24-hour chronograph dial. The hour hand goes round once a day, 24 at the top, noon at the bottom.
// The printed dial is a baked 4-bit bitmap (tools/bake.py) recoloured through its palette; only hands and date are drawn live.
#include <pebble.h>

#if defined(TEST_DIAL) && !defined(TEST_SUB)
#define TEST_SUB 0
#endif

// All sizes in display pixels.
#if defined(PBL_PLATFORM_GABBRO)
#define SUB_DX 58
#define SUB_X 154       // the right subdial's patch, as cropped in tools/bake.py
#define SUB_Y 97
#define SUB_S 68
#define LEFT_X 38       // the same patch in the left subdial
#define SUB_R4 137      // its radius in quarter pixels
#define DATE_Y 90
#define DATE_W 38
#define DATE_H 28
#define CHRONO_LEN 119
#define HUB_R 12
#define DATE_FONT RESOURCE_ID_DATE_24
#define DATE_LINE 24
#else                   // Time 2: rectangular dial, see tools/bake.py
#define SUB_DX 43
#define SUB_X 114
#define SUB_Y 85
#define SUB_S 58
#define LEFT_X 27
#define SUB_R4 111
#define DATE_Y 79
#define DATE_W 37
#define DATE_H 27
#define CHRONO_LEN 104
#define HUB_R 10
#define DATE_FONT RESOURCE_ID_DATE_23
#define DATE_LINE 23
#endif

#define KEY_SETTINGS 1
#define GLANCE_SECONDS 15  // at most; lowering the arm stops the seconds sooner

enum { INK_AUTO, INK_BLACK, INK_WHITE };
enum { SUB_BATTERY, SUB_PHONE, SUB_RAIN, SUB_UV, SUB_EVENT, SUB_MINUTES, SUB_DATE, SUB_TEMP_C, SUB_TEMP_F, SUB_STEPS, SUB_COUNT };  // order = KINDS in tools/bake.py
#if defined(PBL_RGB_BACKLIGHT)
#define HAS_RGB_LIGHT true
#else
#define HAS_RGB_LIGHT false
#endif
enum { CHRONO_OFF, CHRONO_REST, CHRONO_SECONDS };
enum { ROT_OFF, ROT_HOUR, ROT_DAY, ROT_WEEK };
enum { LIGHT_SYSTEM, LIGHT_WHITE, LIGHT_DIAL };
enum { SECS_OFF, SECS_GLANCE, SECS_ALWAYS };

typedef struct {
  uint8_t dial;    // GColor8 argb
  uint8_t ink;
  uint8_t date;
  uint8_t secs;
  uint8_t chrono;  // CHRONO_*: the long thin hand
  uint8_t step;    // hour hand steps on the hour instead of creeping
  uint8_t sub;     // what the right subdial shows
  uint8_t light;   // backlight tint: LIGHT_*
  uint8_t rot;     // the dial colour changes by itself: ROT_*
  uint8_t half;    // 12-hour dial: two turns a day. Sits in what was a padding byte, so older saved settings still load
  uint16_t rot_set; // which of ROT_COLOURS take part, one bit each
  uint8_t left;    // what the left subdial shows: 0 the seconds, else SUB_* + 1. Last, so older saved settings still load
} Settings;

static Settings s_set = {.dial = GColorOrangeARGB8, .ink = INK_AUTO, .date = 1, .secs = SECS_GLANCE, .chrono = 1, .step = 0, .sub = SUB_BATTERY, .light = LIGHT_DIAL, .rot = ROT_OFF, .half = 0, .rot_set = 0x3FF, .left = 0};
static Window *s_win;
static Layer *s_canvas;
static GBitmap *s_dial;
static GColor s_pal[16];  // 0-7 the dial on show, 8-15 the colour being wiped in
static GFont s_date_font;
static GColor s_ink, s_face;  // print and dial colour of the look being drawn, see use_look()
static GColor s_inks[2];      // old and new print colour
static int s_run_left;  // seconds the small seconds hand keeps running after a glance
static bool s_ticking;
static Layer *s_over;         // the central seconds hand, above everything but the hub
static Layer *s_secs;         // the left subdial, repainted alone every second
static uint8_t *s_frame;      // copy of the last full frame while the seconds run
static bool s_frame_ok, s_quick;
// Anything but the running seconds has changed: the next frame is painted in full.
static void redraw(void) { s_frame_ok = false; if (s_canvas) layer_mark_dirty(s_canvas); }
// The last reading from the phone. It lives in RAM only: after a restart the phone sends it again.
static struct { uint8_t kind; int16_t val; int32_t event; time_t at; } s_read[2] = {{.kind = 255, .val = -1}, {.kind = 255, .val = -1}};  // right, left
#define READING_MAX_AGE (100 * SECONDS_PER_MINUTE)  // older than this counts as "no data"

// ------------------------------------------------------------------ colours
static bool ink_is_white(GColor d) {
  if (s_set.ink == INK_BLACK) return false;
  if (s_set.ink == INK_WHITE) return true;
  return d.r * 30 + d.g * 59 + d.b * 11 < 110;  // 0..300
}
// Same order as ROT in tools/config.template.html: neighbours differ clearly
static const uint32_t ROT_COLOURS[10] = {0xFF5500, 0x000055, 0xFFFFAA, 0x005500, 0xFFAA00, 0x000000, 0xAA0000, 0xFFFFFF, 0x005555, 0x0055AA};
static uint8_t s_dial_now;  // the colour on show
static time_t s_due_since;  // a new colour waits for a look at the watch since then
// The colour that should be on show: the chosen one, or today's (this hour's, this week's) pick.
static uint8_t due_dial(void) {
  int n = 0;
  for (int i = 0; i < 10; i++) n += s_set.rot_set >> i & 1;
  if (s_set.rot == ROT_OFF || !n) return s_set.dial;
  // counted from the local date, so it needs no memory and no phone; weeks start on Monday (1 January 1970 was a Thursday)
  time_t now = time(NULL);
  int32_t hours = (now + localtime(&now)->tm_gmtoff) / 3600, days = hours / 24;
  int k = (s_set.rot == ROT_HOUR ? hours : s_set.rot == ROT_DAY ? days : (days + 3) / 7) % n;
  for (int i = 0; i < 10; i++) if ((s_set.rot_set >> i & 1) && k-- == 0) return GColorFromHEX(ROT_COLOURS[i]).argb;
  return s_set.dial;
}
// Fills half of the palette (0 = the look on show, 1 = the next one) for the current colour.
static void fill_look(int half) {
  GColor d = (GColor){.argb = s_dial_now | 0xC0}, ink = ink_is_white(d) ? GColorWhite : GColorBlack, *pal = s_pal + half * 8;
  s_inks[half] = ink;
  for (int i = 0; i < 8; i++) pal[i] = GColorBlack;
  for (int i = 0; i < 4; i++) {
    pal[i].r = (d.r * (3 - i) + ink.r * i + 1) / 3;
    pal[i].g = (d.g * (3 - i) + ink.g * i + 1) / 3;
    pal[i].b = (d.b * (3 - i) + ink.b * i + 1) / 3;
  }
  for (int i = 1; i < 3; i++) {  // 5, 6: soft edge between the black corners and the dial
    pal[4 + i].r = (d.r * i + 1) / 3;
    pal[4 + i].g = (d.g * i + 1) / 3;
    pal[4 + i].b = (d.b * i + 1) / 3;
  }
}
static void use_look(int half) { s_ink = s_inks[half]; s_face = s_pal[half * 8]; }

// ------------------------------------------------------------------ colour change
// The minute hand makes one turn and wipes the dial into its new colour. The dial uses 7 of the 16 palette entries, so the
// new look lives in entries 8-15 and a pixel changes sides by setting its top bit: no second bitmap is needed.
#define WIPE_MS 1200
static Animation *s_wipe;
static int32_t s_wipe_from, s_wipe_sweep;  // the minute hand's resting angle and how far it has turned
static bool s_wipe_lit;
static int s_wipe_frames;
static void tint_light(void);
// Moves the pixels between two angles (clockwise, less than half a turn apart) to the new look.
static void wipe_wedge(int32_t from, int32_t to) {
  GSize z = gbitmap_get_bounds(s_dial).size;
  uint8_t *px = gbitmap_get_data(s_dial);
  uint16_t stride = gbitmap_get_bytes_per_row(s_dial);
  int32_t fx = sin_lookup(from), fy = -cos_lookup(from), tx = sin_lookup(to), ty = -cos_lookup(to);
  for (int y = 0; y < z.h; y++) {
    uint8_t *row = px + y * stride;
    // cross products with both edges, stepped along the row
    int32_t py = y - z.h / 2, f = fx * py + fy * (z.w / 2), t = tx * py + ty * (z.w / 2);
    for (int x = 0; x < z.w; x++, f -= fy, t -= ty) if (f >= 0 && t < 0) row[x >> 1] |= x & 1 ? 0x08 : 0x80;
  }
}
static void wipe_update(Animation *a, const AnimationProgress p) {
  (void)a;
  int32_t to = (int32_t)((int64_t)TRIG_MAX_ANGLE * p / ANIMATION_NORMALIZED_MAX);
  if (to > TRIG_MAX_ANGLE) to = TRIG_MAX_ANGLE;
  while (s_wipe_sweep < to) {
    int32_t next = to - s_wipe_sweep > TRIG_MAX_ANGLE / 4 ? s_wipe_sweep + TRIG_MAX_ANGLE / 4 : to;
    wipe_wedge(s_wipe_from + s_wipe_sweep, s_wipe_from + next);
    s_wipe_sweep = next;
  }
  if (!s_wipe_lit && to > TRIG_MAX_ANGLE / 2) { s_wipe_lit = true; tint_light(); }  // the light follows half way
  s_wipe_frames++;
  redraw();
}
static void wipe_done(Animation *a, bool finished, void *ctx) {
  (void)a; (void)ctx;
  s_wipe = NULL;
  uint8_t *px = gbitmap_get_data(s_dial);
  int n = gbitmap_get_bytes_per_row(s_dial) * gbitmap_get_bounds(s_dial).size.h;
  for (int i = 0; i < n; i++) px[i] &= 0x77;
  memcpy(s_pal, s_pal + 8, 8 * sizeof *s_pal);
  s_inks[0] = s_inks[1];
  if (!s_wipe_lit) tint_light();
  APP_LOG(APP_LOG_LEVEL_INFO, "wipe: %d frames, finished %d", s_wipe_frames, finished);
  redraw();
}
static const AnimationImplementation WIPE = {.update = wipe_update};
static void wipe_stop(void) { if (s_wipe) animation_unschedule(s_wipe); }  // calls wipe_done: the new look is on show at once
// Shows the colour that is due now; `move` wipes it in if it differs from the one on show.
static void change_colours(bool move) {
  wipe_stop();
  s_dial_now = due_dial();
  s_due_since = 0;
  fill_look(1);
  if (memcmp(s_pal, s_pal + 8, 8 * sizeof *s_pal) == 0) { tint_light(); return; }
#if defined(CAPTURE)
  move = false;  // the film draws its own wipe
#endif
  if (move && s_dial && (s_wipe = animation_create())) {
    time_t now = time(NULL);
    s_wipe_from = TRIG_MAX_ANGLE * localtime(&now)->tm_min / 60;
    s_wipe_sweep = s_wipe_frames = 0;
    s_wipe_lit = false;
    animation_set_duration(s_wipe, WIPE_MS);
    animation_set_curve(s_wipe, AnimationCurveEaseInOut);
    animation_set_implementation(s_wipe, &WIPE);
    animation_set_handlers(s_wipe, (AnimationHandlers){.stopped = wipe_done}, NULL);
    if (animation_schedule(s_wipe)) return;
    animation_destroy(s_wipe);
    s_wipe = NULL;
  }
  fill_look(0);  // no animation: switch at once
  tint_light();
  redraw();
}
// The look of whatever sits at this angle on the dial: new once the hand has passed it.
static void look_at(int32_t angle) { use_look(s_wipe && ((angle - s_wipe_from) & (TRIG_MAX_ANGLE - 1)) < s_wipe_sweep); }

// Reads the 24- or 12-hour dial into the bitmap; the right subdial has to be put back afterwards.
static void load_print(void) {
  if (!s_dial) return;
  GSize size = gbitmap_get_bounds(s_dial).size;
  ResHandle h = resource_get_handle(s_set.half ? RESOURCE_ID_DIAL12 : RESOURCE_ID_DIAL);
  uint8_t *px = gbitmap_get_data(s_dial);
  uint16_t stride = gbitmap_get_bytes_per_row(s_dial);
  for (int y = 0; y < size.h; y++) resource_load_byte_range(h, y * (size.w / 2), px + y * stride, size.w / 2);
}
static void load_dial(GSize size) {
  s_dial = gbitmap_create_blank_with_palette(size, GBitmapFormat4BitPalette, s_pal, false);
  if (!s_dial) { APP_LOG(APP_LOG_LEVEL_ERROR, "dial: out of memory"); return; }
  load_print();
}

// What a subdial shows (SUB_*), or -1 for the seconds. side: 0 right, 1 left.
static int side_kind(int side) { return side ? s_set.left - 1 : s_set.sub; }
// Copies the artwork of one subdial into the dial bitmap. Only the round part, as the corners belong to the dial.
static void load_sub(int side) {
  int kind = side_kind(side);
  if (!s_dial || kind < 0) return;
  ResHandle h = resource_get_handle(RESOURCE_ID_SUBS);
  uint8_t *px = gbitmap_get_data(s_dial), line[SUB_S / 2];
  uint16_t stride = gbitmap_get_bytes_per_row(s_dial);
  uint32_t row = SUB_S / 2, base = kind * row * SUB_S;
  int cx = PBL_IF_ROUND_ELSE(2 * SUB_S, 2 * SUB_S + 2);  // the centre in quarter pixels; half a pixel off the middle on Time 2
  for (int y = 0; y < SUB_S; y++) {
    resource_load_byte_range(h, base + y * row, line, row);
    uint8_t *to = px + (SUB_Y + y) * stride;
    for (int x = 0; x < SUB_S; x++) {
      int dx = 4 * x + 2 - cx, dy = 4 * y + 2 - 2 * SUB_S, tx = x + (side ? LEFT_X : SUB_X);
      if (dx * dx + dy * dy > SUB_R4 * SUB_R4) continue;
      uint8_t v = x & 1 ? line[x >> 1] & 15 : line[x >> 1] >> 4;
      to[tx >> 1] = tx & 1 ? (to[tx >> 1] & 0xF0) | v : (to[tx >> 1] & 0x0F) | v << 4;
    }
  }
}

#if defined(CAPTURE)
// Capture build for the store pictures and the film: tools/capture.py sends the clock, the battery level and the colour.
static int s_cap_time = 20083624, s_cap_level = 80, s_cap_left = 50;  // levels in percent of the gauge
#endif
// ------------------------------------------------------------------ right subdial
static bool from_phone(int kind) { return (kind >= SUB_PHONE && kind <= SUB_EVENT) || kind == SUB_TEMP_C || kind == SUB_TEMP_F; }
// Hand angle. The gauges run over 240 degrees from lower left to lower right; without data the hand rests below zero.
static int32_t sub_angle(const struct tm *t, time_t now, int side) {
  int kind = side_kind(side);
  int val = -1, max = 100;
  if (kind == SUB_MINUTES) return TRIG_MAX_ANGLE * (t->tm_min % 30) / 30;
#if defined(CAPTURE)
  if (kind != SUB_MINUTES) { val = side ? s_cap_left : s_cap_level; if (kind == SUB_UV) max = 12; if (kind == SUB_EVENT) max = 30; }
  else
#endif
  if (kind == SUB_BATTERY) val = battery_state_service_peek().charge_percent;
#if defined(PBL_HEALTH)
  else if (kind == SUB_STEPS) {  // the watch counts them itself; read once a minute with the full frame
    if (health_service_metric_accessible(HealthMetricStepCount, time_start_of_today(), now) & HealthServiceAccessibilityMaskAvailable)
      val = health_service_sum_today(HealthMetricStepCount) / 100;
  }
#endif
  else if (s_read[side].kind == kind && now - s_read[side].at < READING_MAX_AGE) {
    if (kind == SUB_EVENT) {
      max = 30;
      // whole minutes left; stays on 0 for the first five minutes of the event
      if (s_read[side].event && now < s_read[side].event + 5 * SECONDS_PER_MINUTE) {
        int32_t left = s_read[side].event - now;
        val = left <= 0 ? 0 : (left + 59) / 60;
      }
    } else {
      val = s_read[side].val;  // temperatures arrive as steps above the scale's lower end
      if (kind == SUB_UV) max = 12;
      if (kind == SUB_TEMP_C) max = 60;
    }
  }
  if (val < 0) return TRIG_MAX_ANGLE * 207 / 360;
  if (val > max) val = max;
  return TRIG_MAX_ANGLE * 240 / 360 + TRIG_MAX_ANGLE * 240 / 360 * val / max;
}

// ------------------------------------------------------------------ hands
// Leaf hands as on the original: narrow waist at the hub, widest near the middle, long dark tip. Full widths.
typedef struct { int8_t tail, base, max_at, max_w, len, tip, edge, slit0, slit1; } Hand;
#if defined(PBL_PLATFORM_GABBRO)
static const Hand HOUR = {0, 5, 40, 20, 74, 3, 4, 16, 65}, MINUTE = {0, 5, 56, 14, 106, 3, 3, 17, 92};
static const Hand SMALL = {8, 3, 15, 9, 27, 2, 2, 7, 23};
#else
static const Hand HOUR = {0, 4, 33, 17, 62, 3, 4, 13, 54}, MINUTE = {0, 4, 45, 12, 84, 3, 3, 14, 73};
static const Hand SMALL = {6, 3, 12, 8, 22, 2, 2, 5, 19};
#endif

// Fills a symmetric outline given as {along, half width} pairs in 1/16 px.
static void shape(GContext *ctx, GPoint o, int32_t angle, const int32_t p[][2], int n, GColor col) {
  GPoint pts[8];
  int32_t s = sin_lookup(angle), c = cos_lookup(angle);
  for (int i = 0; i < 2 * n; i++) {
    int k = i < n ? i : 2 * n - 1 - i;
    int32_t a = p[k][0], x = i < n ? -p[k][1] : p[k][1];
    int32_t dx = (a * s + x * c) / TRIG_MAX_RATIO, dy = (-a * c + x * s) / TRIG_MAX_RATIO;
    pts[i] = GPoint(o.x + ((dx + 8) >> 4), o.y + ((dy + 8) >> 4));
  }
  GPath path = {.num_points = 2 * n, .points = pts, .rotation = 0, .offset = {0, 0}};
  graphics_context_set_fill_color(ctx, col);
  gpath_draw_filled(ctx, &path);
}
// A gap in the dial colour keeps the hand clear of numerals and print. On light dials the hand is black with a lume
// leaf inside, on dark dials it is solid lume.
static void leaf(GContext *ctx, GPoint o, int32_t angle, const Hand *h, int gap, GColor dial, GColor lume) {
  int32_t t = -h->tail * 16, g = gap * 16;
  int32_t halo[3][2] = {{t, h->base * 8 + g}, {h->max_at * 16, h->max_w * 8 + g}, {h->len * 16 + g, h->tip * 8 + g}};
  int32_t body[3][2] = {{t, h->base * 8}, {h->max_at * 16, h->max_w * 8}, {h->len * 16, h->tip * 8}};
  int32_t slit[3][2] = {{h->slit0 * 16, 12}, {h->max_at * 16, (h->max_w - 2 * h->edge) * 8}, {h->slit1 * 16, 6}};
  shape(ctx, o, angle, halo, 3, dial);
  bool dark = gcolor_equal(s_ink, GColorWhite);
  shape(ctx, o, angle, body, 3, dark ? lume : GColorBlack);
  // on near-white dials the lume would hollow the hand out, so there it stays solid black
  if (!dark && dial.r + dial.g + dial.b < 7) shape(ctx, o, angle, slit, 3, lume);
}

static void disc(GContext *ctx, GPoint o, int r, GColor c) {
  graphics_context_set_fill_color(ctx, c);
  graphics_fill_circle(ctx, o, r);
}

static bool has_seconds(void) { return s_set.left == 0 || s_set.chrono == CHRONO_SECONDS; }
static bool seconds_run(void) { return has_seconds() && (s_set.secs == SECS_ALWAYS || (s_set.secs == SECS_GLANCE && s_run_left > 0)); }
static struct tm clock_now(time_t now) {
  struct tm t = *localtime(&now);
#if defined(TEST_TIME)
  int v = TEST_TIME - 100000000;
#elif defined(CAPTURE)
  int v = s_cap_time;
#endif
#if defined(TEST_TIME) || defined(CAPTURE)
  t.tm_mday = v % 100; t.tm_sec = v / 100 % 100; t.tm_min = v / 10000 % 100; t.tm_hour = v / 1000000;
#endif
  return t;
}
static int32_t second_angle(const struct tm *t) {
#if defined(TEST_TIME) || defined(CAPTURE)
  return TRIG_MAX_ANGLE * t->tm_sec / 60;
#endif
  return seconds_run() ? TRIG_MAX_ANGLE * t->tm_sec / 60 : 0;
}
static void hub(GContext *ctx, GPoint o) {
  use_look(s_wipe != NULL);
  disc(ctx, o, HUB_R + 1, s_face);
  disc(ctx, o, HUB_R, s_ink);
  disc(ctx, o, HUB_R - 2, GColorBlack);
  disc(ctx, o, 4, GColorLightGray);
  disc(ctx, o, 2, GColorBlack);
}
// The long thin hand with its spade, at rest or running.
static void long_hand(GContext *ctx, GPoint o, int32_t angle) {
  static const int32_t spade[3][2] = {{0, 16}, {HUB_R * 32, 48}, {HUB_R * 44, 8}};
  look_at(angle);
  graphics_context_set_fill_color(ctx, s_ink);
  if (angle == 0) graphics_fill_rect(ctx, GRect(o.x, o.y - CHRONO_LEN, 1, CHRONO_LEN), 0, GCornerNone);
  else {
    int32_t s = sin_lookup(angle), c = cos_lookup(angle);
    graphics_context_set_stroke_color(ctx, s_ink);
    graphics_context_set_stroke_width(ctx, 1);  // as thin as at rest
    graphics_draw_line(ctx, o, GPoint(o.x + CHRONO_LEN * s / TRIG_MAX_RATIO, o.y - CHRONO_LEN * c / TRIG_MAX_RATIO));
  }
  shape(ctx, o, angle + TRIG_MAX_ANGLE / 2, spade, 3, s_ink);
}
// The day of the month as a number, centred at c in the current ink: nobody should have to count steps on a scale.
static void day_number(GContext *ctx, GPoint c, int day) {
  char d[4];
  snprintf(d, sizeof d, "%d", day);
  graphics_context_set_text_color(ctx, s_ink);
  GSize ts = graphics_text_layout_get_content_size(d, s_date_font, GRect(0, 0, 80, 40), GTextOverflowModeWordWrap, GTextAlignmentCenter);
  graphics_draw_text(ctx, d, s_date_font, GRect(c.x - 40, c.y - ts.h / 2 - DATE_LINE / 12 - 1, 80, ts.h + 6),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}
// Paints the whole face with its centre at o; b is the full screen in the same coordinates.
static void paint(GContext *ctx, GRect b, GPoint o, int shift, int ub_h) {
  time_t now = time(NULL);
  struct tm t = clock_now(now);
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  if (s_dial) graphics_draw_bitmap_in_rect(ctx, s_dial, GRect(b.origin.x, b.origin.y - shift, b.size.w, b.size.h));

  GColor lume = GColorPastelYellow;
  // totalisers: running seconds on the left, the chosen reading on the right
  GPoint l = GPoint(o.x - SUB_DX, o.y), r = GPoint(o.x + SUB_DX, o.y);
  int32_t sa = side_kind(1) < 0 ? second_angle(&t) : sub_angle(&t, now, 1), ma = sub_angle(&t, now, 0);
  look_at(TRIG_MAX_ANGLE * 3 / 4);
  if (side_kind(1) == SUB_DATE) day_number(ctx, GPoint(l.x, l.y), t.tm_mday);
  else { leaf(ctx, l, sa, &SMALL, 1, s_face, lume); disc(ctx, l, 4, s_ink); }
  look_at(TRIG_MAX_ANGLE / 4);
  if (side_kind(0) == SUB_DATE) day_number(ctx, GPoint(r.x, r.y), t.tm_mday);
  else { leaf(ctx, r, ma, &SMALL, 1, s_face, lume); disc(ctx, r, 4, s_ink); }

  // the chronograph hand lies under the main hands so it never cuts them
  if (s_set.chrono == CHRONO_REST) long_hand(ctx, o, 0);

  int turn = s_set.half ? 720 : 1440;  // minutes in one turn of the hour hand
  int32_t ha = TRIG_MAX_ANGLE * ((t.tm_hour * 60 + (s_set.step ? 0 : t.tm_min)) % turn) / turn, mina = TRIG_MAX_ANGLE * t.tm_min / 60;
  look_at(ha);
  leaf(ctx, o, ha, &HOUR, 2, s_face, lume);
  if (s_wipe) mina = s_wipe_from + s_wipe_sweep;
  use_look(s_wipe != NULL);  // the wiping hand and the hub already wear the new colour
  leaf(ctx, o, mina, &MINUTE, 2, s_face, lume);
  // Date window in place of the 12. The hour hand never reaches it and it is drawn over the minute hand, so the
  // date can be read around half past as well.
  if (s_set.date) {
    look_at(TRIG_MAX_ANGLE / 2);
    int dy = o.y + DATE_Y - DATE_H / 2, dmax = b.origin.y + ub_h - DATE_H - 1;  // Quick View: stay fully visible
    GRect w = GRect(o.x - DATE_W / 2, dy < dmax ? dy : dmax, DATE_W, DATE_H);
    bool dark = gcolor_equal(s_ink, GColorWhite);
    graphics_context_set_fill_color(ctx, s_ink);
    graphics_fill_rect(ctx, w, 3, GCornersAll);
    graphics_context_set_fill_color(ctx, dark ? GColorBlack : GColorWhite);
    graphics_fill_rect(ctx, grect_inset(w, GEdgeInsets(2)), 2, GCornersAll);
    char d[4];
    snprintf(d, sizeof d, "%d", t.tm_mday);
    graphics_context_set_text_color(ctx, s_ink);
    GSize ts = graphics_text_layout_get_content_size(d, s_date_font, GRect(0, 0, 80, 40), GTextOverflowModeWordWrap, GTextAlignmentCenter);
    graphics_draw_text(ctx, d, s_date_font, GRect(w.origin.x - 10, w.origin.y + (DATE_H - ts.h) / 2 - DATE_LINE / 12 - 1, DATE_W + 20, ts.h + 6),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  }

  hub(ctx, o);
}

// Battery: a second tick changes nothing but the left subdial, so the rest comes from a copy of the last full frame
// and only that subdial is painted again, clipped by its own layer.
#if defined(PROFILE)
static int s_ms[2], s_n[2];
static uint32_t ms_now(void) { time_t t; uint16_t m; time_ms(&t, &m); return (uint32_t)t * 1000 + m; }
static uint32_t s_t0;
static void spent(int i) {
  s_ms[i] += ms_now() - s_t0; s_n[i]++;
  if (i == 0 || s_n[1] % 5 == 0) APP_LOG(APP_LOG_LEVEL_INFO, "paint: full %d ms (%d), seconds %d ms (%d)", s_n[0] ? s_ms[0] / s_n[0] : 0, s_n[0], s_n[1] ? s_ms[1] / s_n[1] : 0, s_n[1]);
}
#endif
static bool frame_copy(GContext *ctx, bool save) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return false;
  int h = gbitmap_get_bounds(fb).size.h, n = 0;
  if (!s_frame) {
    for (int y = 0; y < h; y++) { GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y); n += r.max_x - r.min_x + 1; }
    s_frame = malloc(n);
  }
  uint8_t *p = s_frame;
  for (int y = 0; y < h && s_frame; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y);
    n = r.max_x - r.min_x + 1;
    if (save) memcpy(p, r.data + r.min_x, n); else memcpy(r.data + r.min_x, p, n);
    p += n;
  }
  graphics_release_frame_buffer(ctx, fb);
  return s_frame != NULL;
}
#if defined(SELFTEST)
// Development check: a frame made from the copy must equal the same second painted in full.
static uint32_t s_hash;
static int s_hash_shift;  // Quick View may slide the dial between the two frames
static bool s_check;
static uint32_t s_rows[2][260], s_cols[2][260];  // to say where the frames differ
static uint32_t frame_hash(GContext *ctx, int k) {
  for (int i = 0; i < 260; i++) s_rows[k][i] = s_cols[k][i] = 7;
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  uint32_t q = 2166136261u;
  for (int y = 0; fb && y < gbitmap_get_bounds(fb).size.h; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y);
    for (int x = r.min_x; x <= r.max_x; x++) {
      q = (q ^ r.data[x]) * 16777619u;
      s_rows[k][y] = (s_rows[k][y] ^ r.data[x]) * 16777619u;
      s_cols[k][x] = (s_cols[k][x] ^ r.data[x]) * 16777619u;
    }
  }
  if (fb) graphics_release_frame_buffer(ctx, fb);
  return q;
}
static void check_later(void *d) { (void)d; s_check = true; redraw(); }
#endif
static int shift_now(int *ub_h) {
  Layer *root = window_get_root_layer(s_win);
  int h = layer_get_bounds(root).size.h;
  *ub_h = layer_get_unobstructed_bounds(root).size.h;
  return (h - *ub_h) / 2;  // Timeline Quick View: the whole dial moves up and stays centred
}
static void update_proc(Layer *layer, GContext *ctx) {
#if defined(PROFILE)
  s_t0 = ms_now();
#endif
  s_quick = s_ticking && !s_wipe && s_frame_ok && frame_copy(ctx, false);
  if (s_quick) return;  // the layers above add the seconds
  int ub_h, shift = shift_now(&ub_h);
  GRect b = layer_get_bounds(layer);
  paint(ctx, b, GPoint(b.size.w / 2, b.size.h / 2 - shift), shift, ub_h);
  s_frame_ok = s_ticking && !s_wipe && frame_copy(ctx, true);
}
static void seconds_proc(Layer *layer, GContext *ctx) {
  if (!s_quick || s_set.left) return;
  GRect f = layer_get_frame(layer), b = layer_get_bounds(window_get_root_layer(s_win));
  int ub_h, shift = shift_now(&ub_h);
  b.origin = GPoint(-f.origin.x, -f.origin.y);
  paint(ctx, b, GPoint(b.origin.x + b.size.w / 2, b.origin.y + b.size.h / 2 - shift), shift, ub_h);
}
// Clipping softens a hand differently right at the subdial layer's edge, so its outermost pixels come from the copy.
static void mend_edge(GContext *ctx) {
  GRect f = layer_get_frame(s_secs);
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  uint8_t *p = s_frame;
  for (int y = 0; y < f.origin.y + f.size.h; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y);
    int in = y - f.origin.y;
    for (int x = 0; in >= 0 && x < f.size.w; x++) {
      bool rim = in < 2 || in >= f.size.h - 2 || x < 2 || x >= f.size.w - 2;
      int at = f.origin.x + x;
      if (rim && at >= r.min_x && at <= r.max_x) r.data[at] = p[at - r.min_x];
    }
    p += r.max_x - r.min_x + 1;
  }
  graphics_release_frame_buffer(ctx, fb);
}
static void over_proc(Layer *layer, GContext *ctx) {
  int ub_h, shift = shift_now(&ub_h);
  GRect b = layer_get_bounds(layer);
  if (s_quick && !s_set.left) mend_edge(ctx);
  if (s_set.chrono == CHRONO_SECONDS) {
    time_t now = time(NULL);
    struct tm t = clock_now(now);
    GPoint o = GPoint(b.size.w / 2, b.size.h / 2 - shift);
    long_hand(ctx, o, second_angle(&t));
    hub(ctx, o);
  }
#if defined(PROFILE)
  if (!s_wipe) spent(s_quick);
#endif
#if defined(SELFTEST)
  if (s_quick && time(NULL) % 3 == 0) { s_hash = frame_hash(ctx, 0); s_hash_shift = shift; app_timer_register(30, check_later, NULL); }
  if (s_quick || !s_check) return;
  s_check = false;
  if (s_hash_shift != shift || s_wipe) return;
  bool same = frame_hash(ctx, 1) == s_hash;
  int x0 = 999, x1 = -1, y0 = 999, y1 = -1;
  for (int i = 0; i < 260; i++) {
    if (s_rows[0][i] != s_rows[1][i]) { if (i < y0) y0 = i; y1 = i; }
    if (s_cols[0][i] != s_cols[1][i]) { if (i < x0) x0 = i; x1 = i; }
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "selftest: %s x %d-%d y %d-%d", same ? "same" : "DIFFERENT", x0, x1, y0, y1);
#endif
}
static void place_seconds(void) {
  GRect b = layer_get_bounds(window_get_root_layer(s_win));
  int ub_h, shift = shift_now(&ub_h);
  layer_set_frame(s_secs, GRect(b.size.w / 2 - SUB_DX - SUB_S / 2, b.size.h / 2 - shift - SUB_S / 2, SUB_S, SUB_S));
}

// ------------------------------------------------------------------ time and seconds
static void set_tick(void);
static void tint_light(void);
static void say_hello(void *d);
// Asks the phone for a fresh reading now and then; the answer also carries the settings.
static void ask_phone(const struct tm *t) {
  int every = 0;
  for (int i = 0; i < 2; i++) {
    int kind = side_kind(i);
    if (!from_phone(kind)) continue;
    bool passed = kind == SUB_EVENT && s_read[i].event && time(NULL) >= s_read[i].event + 5 * SECONDS_PER_MINUTE;
    int m = passed ? 2 : kind == SUB_EVENT ? 10 : 30;
    if (!every || m < every) every = m;
  }
  if (every && t->tm_min % every == 0) say_hello(NULL);
}
static void tick(struct tm *t, TimeUnits changed) {
  if (changed & MINUTE_UNIT) {
    ask_phone(t);
    // Animations run only when somebody is looking: a new colour waits for the next look. If no look is
    // noticed, say on a desk, it is switched quietly: after half an hour, or 9 hours for the daily and weekly change.
    if (due_dial() == s_dial_now) s_due_since = 0;
    else if (!s_due_since) s_due_since = time(NULL);
    else if (time(NULL) - s_due_since >= (s_set.rot == ROT_HOUR ? 30 * SECONDS_PER_MINUTE : 9 * SECONDS_PER_HOUR)) change_colours(false);
  }
  if (s_set.secs == SECS_GLANCE && s_run_left > 0) s_run_left--;
  bool want = seconds_run();
  if (want != s_ticking) { set_tick(); redraw(); }
  else if (changed & MINUTE_UNIT) redraw();
  else layer_mark_dirty(s_canvas);  // only the seconds moved
}
static void set_tick(void) {
  s_ticking = seconds_run();
  tick_timer_service_subscribe(s_ticking ? SECOND_UNIT : MINUTE_UNIT, tick);
#if defined(SELFTEST)
  APP_LOG(APP_LOG_LEVEL_INFO, "seconds %s", s_ticking ? "run" : "rest");
#endif
  if (!s_ticking && s_frame) { free(s_frame); s_frame = NULL; s_frame_ok = false; }
}
// Somebody looks at the watch.
static void glance(void) {
  if (s_due_since && due_dial() != s_dial_now) change_colours(true);
  if (s_set.secs != SECS_GLANCE || !has_seconds()) return;
  s_run_left = GLANCE_SECONDS;
  if (!s_ticking) set_tick();
  redraw();
}
// Looking at the watch, as in Kasumi: the screen turns from facing away to facing up within 2 s, the forearm tilts
// towards the face (y low), and it holds still for a moment. Desk and keyboard wobbles do not count, unlike with the
// tap service. Thresholds in milli-g, measured on a Time 2 (2026-12-01). Lowering the arm stops the seconds at once.
#define RAISE_SAMPLES 20  // at 10 Hz
#define GLANCE_MAX_Y 500
static void accel_handler(AccelData *data, uint32_t num) {
  static int up, away, down_ago = 99, ysum;
  static bool armed = true, raised;
  for (uint32_t i = 0; i < num; i++) {
    if (data[i].did_vibrate) continue;
    int x = data[i].x, z = data[i].z;
    if (z > -400) down_ago = 0;
    else if (down_ago < 99) down_ago++;
    if (!(z < -550 && x > -450 && x < 450)) {
      up = 0; armed = true;
      if (raised && ++away >= 5) {
        raised = false;
        if (s_run_left > 0) { s_run_left = 0; set_tick(); redraw(); }
      }
      continue;
    }
    away = 0;
    if (up < 3) ysum = (up ? ysum : 0) + data[i].y;
    if (++up >= 3 && armed) {
      armed = false;
      if (down_ago <= RAISE_SAMPLES + up && ysum / 3 < GLANCE_MAX_Y) {
        raised = true;
#if defined(PROFILE)
        APP_LOG(APP_LOG_LEVEL_INFO, "look");
#endif
        glance();
      }
    }
  }
}
// Measured from photos of a Time 2 under known LED colours: the LED's blue is about twice too strong, so its
// plain white washes warm dials out to pink and turns white ones blue. LIGHT_WHITE balances it. LIGHT_DIAL also leans
// towards the dial: strongly for light dials (black print stays black), barely for dark ones, whose white print needs white light.
#if defined(PBL_RGB_BACKLIGHT)
static void tint_light(void) {
  static const uint8_t white[3] = {255, 170, 90};
  // Light dials with a warm hue, by the dial's own share of green and blue (0-3). Ivory gets half the blue of white:
  // in the same light the two look alike, because blue is all that tells them apart.
  static const uint8_t warm_g[4] = {63, 63, 143, 170}, warm_b[4] = {15, 30, 45, 90};
  if (s_set.light == LIGHT_SYSTEM) { light_set_system_color(); return; }
  GColor d = (GColor){.argb = s_dial_now};
  int c[3] = {d.r, d.g, d.b}, hi = 1;
  for (int i = 0; i < 3; i++) if (c[i] > hi) hi = c[i];
  bool plain = s_set.light == LIGHT_WHITE || (c[0] == c[1] && c[1] == c[2]);
  uint32_t rgb = 0;
  if (!plain && c[0] == hi && !ink_is_white(d)) rgb = 255 << 16 | warm_g[c[1] * 3 / hi] << 8 | warm_b[c[2] * 3 / hi];
  else {
    int mix = plain ? 0 : ink_is_white(d) ? 15 : 60;
    for (int i = 0; i < 3; i++) {
      int v = (255 * (100 - mix) + 255 * c[i] / hi * mix) / 100;
      rgb = rgb << 8 | (uint32_t)(v * v / 255 * white[i] / 255);  // the LED is linear, the eye is not
    }
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "backlight %06x for dial %02x", (unsigned)rgb, s_dial_now);
  light_set_color_rgb888(rgb);
}
#else
static void tint_light(void) {}  // Round 2 has a plain backlight
#endif
static void light_handler(bool on) { if (on) { tint_light(); glance(); } }  // a notification resets the tint
static void focus_handler(bool in) { if (in) tint_light(); }
static void apply_triggers(void) {
  accel_data_service_unsubscribe();
  backlight_service_unsubscribe();
  bool looks = (s_set.secs == SECS_GLANCE && has_seconds()) || s_set.rot != ROT_OFF;
  if (looks) {
    accel_data_service_subscribe(5, accel_handler);
    accel_service_set_sampling_rate(ACCEL_SAMPLING_10HZ);
  }
  if (looks || (HAS_RGB_LIGHT && s_set.light != LIGHT_SYSTEM)) backlight_service_subscribe(light_handler);
  tint_light();
  set_tick();
}

// ------------------------------------------------------------------ settings
static void sanitise(void) {
  s_set.dial |= 0xC0;
  if (s_set.ink > INK_WHITE) s_set.ink = INK_AUTO;
  if (s_set.secs > SECS_ALWAYS) s_set.secs = SECS_GLANCE;
  if (s_set.sub >= SUB_COUNT) s_set.sub = SUB_BATTERY;
  if (s_set.left > SUB_COUNT) s_set.left = 0;
  if (s_set.chrono > CHRONO_SECONDS) s_set.chrono = CHRONO_REST;
  if (s_set.half > 1) s_set.half = 0;
  if (s_set.rot > ROT_WEEK) s_set.rot = ROT_OFF;
  if (s_set.light > LIGHT_DIAL) s_set.light = LIGHT_DIAL;
}
#if !defined(TEST_DIAL)
#if defined(CAPTURE)
static void capture_drawn(void *d) {
  (void)d;
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) == APP_MSG_OK) { dict_write_int32(out, MESSAGE_KEY_P_KIND, s_cap_time); app_message_outbox_send(); }
}
#endif
static void inbox(DictionaryIterator *it, void *ctx) {
  (void)ctx;
  Tuple *t;
#if defined(CAPTURE)
  if (!(t = dict_find(it, MESSAGE_KEY_P_EVENT))) return;
  s_cap_time = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_P_VAL))) s_cap_level = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_L_VAL))) s_cap_left = t->value->int32;
  redraw();
  app_timer_register(90, capture_drawn, NULL);
#endif
  bool any = false;
  Settings old = s_set;
  if ((t = dict_find(it, MESSAGE_KEY_S_DIAL))) { s_set.dial = GColorFromHEX(t->value->int32 & 0xFFFFFF).argb; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_INK))) { s_set.ink = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_DATE))) { s_set.date = t->value->int32 != 0; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_SECS))) { s_set.secs = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_CHRONO))) { s_set.chrono = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_STEP))) { s_set.step = t->value->int32 != 0; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_ROT))) { s_set.rot = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_ROTSET))) { s_set.rot_set = t->value->int32 & 0x3FF; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_LEFT))) { s_set.left = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_HOURS))) { s_set.half = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_LIGHT))) { s_set.light = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_SUB))) { s_set.sub = t->value->int32; any = true; }
#if !defined(CAPTURE)
  const uint32_t keys[2][3] = {{MESSAGE_KEY_P_KIND, MESSAGE_KEY_P_VAL, MESSAGE_KEY_P_EVENT}, {MESSAGE_KEY_L_KIND, MESSAGE_KEY_L_VAL, MESSAGE_KEY_L_EVENT}};
  for (int i = 0; i < 2; i++) {
    if (!(t = dict_find(it, keys[i][0]))) continue;
    int was_val = s_read[i].val, was_kind = s_read[i].kind;
    int32_t was_event = s_read[i].event;
    s_read[i].kind = t->value->int32;
    s_read[i].val = (t = dict_find(it, keys[i][1])) ? t->value->int32 : -1;
    s_read[i].event = (t = dict_find(it, keys[i][2])) ? t->value->int32 : 0;
    s_read[i].at = time(NULL);
    APP_LOG(APP_LOG_LEVEL_INFO, "reading %d: kind %d val %d event in %d s", i, s_read[i].kind, s_read[i].val, s_read[i].event ? (int)(s_read[i].event - s_read[i].at) : -1);
    if (was_val != s_read[i].val || was_kind != s_read[i].kind || was_event != s_read[i].event) redraw();
  }
#endif
  if (!any) return;
  sanitise();
  if (memcmp(&old, &s_set, sizeof old) == 0) return;  // the phone repeats the settings with every reading
  persist_write_data(KEY_SETTINGS, &s_set, sizeof s_set);
  APP_LOG(APP_LOG_LEVEL_INFO, "settings: dial %02x ink %d date %d secs %d chrono %d sub %d half %d", s_set.dial, s_set.ink, s_set.date, s_set.secs, s_set.chrono, s_set.sub, s_set.half);
  if (old.sub != s_set.sub || old.half != s_set.half || old.left != s_set.left) {
    wipe_stop();
    load_print();
    load_sub(0);
    load_sub(1);
  }
  apply_triggers();
  change_colours(true);
  redraw();
}
#endif
static void say_hello(void *d) {
  (void)d;
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) == APP_MSG_OK) { dict_write_int8(out, MESSAGE_KEY_HELLO, 1); app_message_outbox_send(); }
}
static void battery_handler(BatteryChargeState c) { (void)c; if (side_kind(0) == SUB_BATTERY || side_kind(1) == SUB_BATTERY) redraw(); }
static void ub_change(AnimationProgress p, void *ctx) { (void)p; (void)ctx; place_seconds(); redraw(); }

static void win_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);
  load_dial(b.size);
  load_sub(0);
  load_sub(1);
  s_canvas = layer_create(b);
  layer_set_update_proc(s_canvas, update_proc);
  layer_add_child(root, s_canvas);
  s_secs = layer_create(GRect(0, 0, SUB_S, SUB_S));
  layer_set_update_proc(s_secs, seconds_proc);
  layer_add_child(s_canvas, s_secs);
  s_over = layer_create(b);
  layer_set_update_proc(s_over, over_proc);
  layer_add_child(s_canvas, s_over);
  place_seconds();
}
static void win_unload(Window *w) { (void)w; wipe_stop(); free(s_frame); layer_destroy(s_over); layer_destroy(s_secs); layer_destroy(s_canvas); if (s_dial) gbitmap_destroy(s_dial); }

int main(void) {
  int size = persist_get_size(KEY_SETTINGS);
  if (size == (int)sizeof s_set || size == (int)offsetof(Settings, left)) persist_read_data(KEY_SETTINGS, &s_set, size);
#if defined(TEST_DIAL)
  s_set = (Settings){.dial = GColorFromHEX(TEST_DIAL).argb, .date = 1, .secs = SECS_GLANCE, .chrono = 1, .sub = TEST_SUB};
#endif
  sanitise();
  s_dial_now = due_dial();
  fill_look(0);
  s_date_font = fonts_load_custom_font(resource_get_handle(DATE_FONT));
  s_win = window_create();
  window_set_window_handlers(s_win, (WindowHandlers){.load = win_load, .unload = win_unload});
  window_stack_push(s_win, false);
  apply_triggers();
  glance();
  battery_state_service_subscribe(battery_handler);
  app_focus_service_subscribe_handlers((AppFocusHandlers){.did_focus = focus_handler});
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){.change = ub_change}, NULL);
#if !defined(TEST_DIAL)
  app_message_register_inbox_received(inbox);
  app_message_open(400, 32);
  app_timer_register(1500, say_hello, NULL);
#endif
  APP_LOG(APP_LOG_LEVEL_INFO, "One Turn a Day ready, heap free %u", (unsigned)heap_bytes_free());
  app_event_loop();
  accel_data_service_unsubscribe();
  backlight_service_unsubscribe();
  battery_state_service_unsubscribe();
  app_focus_service_unsubscribe();
  tick_timer_service_unsubscribe();
  window_destroy(s_win);
  fonts_unload_custom_font(s_date_font);
}
