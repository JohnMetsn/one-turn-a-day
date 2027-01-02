// One Turn a Day: a 24-hour chronograph dial. The hour hand goes round once a day, 24 at the top, noon at the bottom
// (or the other way round, like the sun).
// The printed dial is a baked 4-bit bitmap (tools/bake.py) recoloured through its palette; only hands and date are drawn live.
#include <pebble.h>
#include "look_watch.h"
#include "words.h"

#if defined(TEST_DIAL) && !defined(TEST_SUB)
#define TEST_SUB 0
#endif

#if defined(PBL_PLATFORM_APLITE) || defined(PBL_PLATFORM_BASALT) || defined(PBL_PLATFORM_DIORITE) || defined(PBL_PLATFORM_FLINT)
#define SMALL_RECT  // 144 x 168: every older watch but Time Round
#endif
// All sizes in display pixels. While Timeline Quick View covers the bottom of the screen, the dial takes the shape of what is
// left (PEEK_H rows): a second artwork with its own geometry. The first Pebbles and Time Round have no Quick View.
typedef struct {
  int16_t sub_dx, sub_dy;       // the subdials' centres from the middle
  int16_t sub_s;                // side of a subdial's patch, as cropped in tools/bake.py
  int16_t date_y, date_w, date_h;
  int16_t chrono_len, hub_r;
  int16_t sub_x, left_x, sub_y; // where the right and the left patch go
  int16_t sub_r4;               // their radius in quarter pixels
  int16_t off_x, off_y;         // the subdial's centre off the middle of its patch, in quarter pixels
} Geometry;
// Leaf hands as on the original: narrow waist at the hub, widest near the middle, long dark tip. Full widths.
typedef struct { int8_t tail, base, max_at, max_w, len, tip, edge, slit0, slit1; } Hand;
typedef struct { Geometry g; Hand hour, minute, small; } Layout;
// The optional third subdial below the centre, LOW in tools/bake.py: its centre and half the side of its patch. It takes the
// place of the words there, and like them it gives way to Quick View. Without the date window there is room for one as large
// as the other two, BIGS in tools/bake.py: then the numeral at the bottom makes way, like those at 3 and 9.
// DATE_UP: the date window's centre when it stands there instead, see date_up(). Half way between the resting hand's spade and
// the numeral at the bottom of the 12-hour dial.
#if defined(PBL_PLATFORM_GABBRO)
#define BIG_DY 56
#define DATE_UP 54
#define BIG_X 98
#define BIG_Y 156
#define BIG_W 64
#define BIG_H 82
#define LOW_DY 46
#define LOW_HALF 27
static const Hand LOW_HAND = {6, 3, 11, 8, 20, 2, 2, 6, 16};
#define PEEK_H 162
static const Layout FULL = {{58, 0, 68, 90, 38, 28, 119, 12, 154, 38, 97, 137, 0, 0},
  {0, 5, 40, 20, 74, 3, 4, 16, 65}, {0, 5, 56, 14, 106, 3, 3, 17, 92}, {8, 3, 15, 9, 27, 2, 2, 7, 23}};
static const Layout PEEK = {{59, 8, 48, 47, 38, 24, 71, 9, 165, 47, 65, 93, 0, 0},
  {0, 5, 22, 16, 40, 3, 4, 10, 34}, {0, 5, 32, 12, 60, 3, 3, 12, 51}, {6, 3, 10, 8, 18, 2, 2, 5, 15}};
#define DATE_FONT RESOURCE_ID_DATE_24
#define DATE_LINE 24
#elif defined(PBL_PLATFORM_CHALK)
#define BIG_DY 41
#define DATE_UP 36
#define BIG_X 68
#define BIG_Y 110
#define BIG_W 44
#define BIG_H 60
#define LOW_DY 29
#define LOW_HALF 20
static const Hand LOW_HAND = {4, 2, 8, 6, 15, 2, 2, 4, 12};
static const Layout FULL = {{40, 0, 48, 60, 27, 19, 77, 8, 106, 26, 66, 93, 0, 0},
  {0, 4, 27, 15, 50, 3, 3, 11, 44}, {0, 3, 38, 10, 71, 2, 3, 12, 62}, {5, 2, 10, 7, 18, 2, 2, 4, 15}};
#define DATE_FONT RESOURCE_ID_DATE_17
#define DATE_LINE 17
#elif defined(SMALL_RECT)
#define BIG_DY 45
#define DATE_UP 33
#define BIG_X 50
#define BIG_Y 107
#define BIG_W 44
#define BIG_H 51
#define LOW_DY 28
#define LOW_HALF 19
static const Hand LOW_HAND = {4, 2, 7, 6, 14, 2, 3, 4, 11};
static const Layout FULL = {{32, 0, 42, 58, 27, 19, 72, 7, 83, 19, 63, 80, 0, 0},
  {0, 3, 24, 15, 44, 3, 3, 10, 40}, {0, 3, 32, 9, 58, 2, 3, 10, 54}, {4, 2, 8, 6, 16, 2, 3, 4, 13}};
#if !defined(PBL_PLATFORM_APLITE)
#define PEEK_H 117
static const Layout PEEK = {{30, 0, 28, 37, 27, 19, 48, 6, 88, 28, 44, 56, 0, 2},
  {0, 3, 17, 12, 31, 3, 3, 8, 27}, {0, 3, 25, 8, 46, 2, 3, 9, 42}, {3, 2, 5, 5, 10, 2, 2, 3, 8}};
#endif
#define DATE_FONT RESOURCE_ID_DATE_17
#define DATE_LINE 17
#else                   // Time 2: rectangular dial, see tools/bake.py
#define BIG_DY 55
#define DATE_UP 45
#define BIG_X 72
#define BIG_Y 140
#define BIG_W 56
#define BIG_H 69
#define LOW_DY 39
#define LOW_HALF 26
static const Hand LOW_HAND = {5, 3, 11, 7, 19, 2, 2, 5, 16};
#define PEEK_H 170
static const Layout FULL = {{43, 0, 58, 79, 37, 27, 104, 10, 114, 27, 85, 111, 2, 0},
  {0, 4, 33, 17, 62, 3, 4, 13, 54}, {0, 4, 45, 12, 84, 3, 3, 14, 73}, {6, 3, 12, 8, 22, 2, 2, 5, 19}};
static const Layout PEEK = {{40, 0, 44, 51, 35, 25, 75, 9, 118, 38, 63, 87, 0, 0},
  {0, 4, 24, 15, 44, 3, 4, 11, 38}, {0, 4, 35, 11, 64, 3, 3, 12, 55}, {5, 3, 9, 7, 17, 2, 2, 4, 14}};
#define DATE_FONT RESOURCE_ID_DATE_23
#define DATE_LINE 23
#endif
#define SUB_S_MAX 68
// The first Pebbles give an app 2 kB of stack, and the system's text drawing alone takes much of it. What is kept out of line
// here does not add its own share to the deepest calls.
#define DEEP __attribute__((noinline))
static Layout L;             // what is drawn now: one of the two, or in between while Quick View slides
#if defined(PEEK_H)
static bool s_peek;          // which artwork s_dial holds
#define ART (s_peek ? &PEEK : &FULL)
#else
#define s_peek false
#define ART (&FULL)
#endif

#define KEY_SETTINGS 1
// The wearer's own words come from the phone as pixels, 2 bits each, for both WORDS_BOX one after the other
#define KEY_WORDS_ID 3     // tells the phone which words are here; missing while they are being replaced
#define KEY_WORDS_PART 100  // and on, WORDS_PART bytes each
#define WORDS_PART 200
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
// where the 0 goes in place of the 24: ZEROS in tools/bake.py
#if defined(PBL_PLATFORM_CHALK)
#define ZERO_W 40
#define ZERO_H 24
#define ZERO_X 70
#define ZERO_Y 18
#define ZERO_NOON_Y 138
#elif defined(SMALL_RECT)
#define ZERO_W 40
#define ZERO_H 24
#define ZERO_X 52
#define ZERO_Y 14
#define ZERO_NOON_Y 130
#define PEEK_ZERO_Y 9
#define PEEK_ZERO_NOON_Y 85
#else
#define ZERO_W 44
#define ZERO_H 28
#define ZERO_X PBL_IF_ROUND_ELSE(108, 78)
#define ZERO_Y PBL_IF_ROUND_ELSE(27, 22)
#define ZERO_NOON_Y PBL_IF_ROUND_ELSE(205, 179)
#define PEEK_ZERO_Y PBL_IF_ROUND_ELSE(20, 18)
#define PEEK_ZERO_NOON_Y PBL_IF_ROUND_ELSE(115, 124)
#endif
enum { TEXT_ORIGINAL, TEXT_OFF, TEXT_OWN };
enum { HOURS_24, HOURS_12, HOURS_NOON };  // NOON: 24 hours with noon on top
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
  uint8_t hours;   // which dial: HOURS_*. Sits in what was a padding byte, so older saved settings still load
  uint16_t rot_set; // which of ROT_COLOURS take part, one bit each
  uint8_t left;    // what the left subdial shows: 0 the seconds, else SUB_* + 1. From here on newer than 0.5, so older saved settings still load
  uint8_t no_lamp; // do not turn the light on at a look. Was a zero padding byte, so saved settings of 1.0 load with the light on
  uint8_t zero;    // 0 instead of 24 on the 24-hour dials. Newer than 1.2, whose saved settings end before it
  uint8_t words;   // the words above the centre in the low 4 bits, those below it in the high ones: TEXT_*. In 1.3 from the start
  uint8_t low;     // what the subdial below the centre shows: 0 there is none, else SUB_* + 1. Newer than 1.3
  uint8_t spare;   // was padding
  uint8_t more[8]; // colours beyond ROT_COLOURS that take part, one bit for each of the 64. Newer than 1.5, whose saved settings end before it
} Settings;
_Static_assert(offsetof(Settings, zero) == 14, "settings saved by 1.1 and 1.2 are 14 bytes long");
_Static_assert(offsetof(Settings, low) == 16, "settings saved by 1.3 are 16 bytes long");
_Static_assert(offsetof(Settings, more) == 18, "settings saved by 1.4 and 1.5 are 18 bytes long");

static Settings s_set = {.dial = GColorOrangeARGB8, .ink = INK_AUTO, .date = 1, .secs = SECS_GLANCE, .chrono = 1, .step = 0, .sub = SUB_BATTERY, .light = LIGHT_DIAL, .rot = ROT_OFF, .hours = HOURS_24, .rot_set = 0x3FF, .left = 0};
static Window *s_win;
static Layer *s_canvas;
static GBitmap *s_dial;
#if defined(PBL_BW)
static GBitmap *s_next;  // black and white has no palette to recolour, so a new look is wiped in from a second bitmap
#endif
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
static time_t s_frame_min;    // the minute that copy shows
// Anything but the running seconds has changed: the next frame is painted in full.
static void redraw(void) { s_frame_ok = false; if (s_canvas) layer_mark_dirty(s_canvas); }
// The last reading from the phone. It lives in RAM only: after a restart the phone sends it again.
static struct { uint8_t kind; int16_t val; int32_t event; time_t at; } s_read[3] = {{.kind = 255, .val = -1}, {.kind = 255, .val = -1}, {.kind = 255, .val = -1}};  // right, left, below
#define READING_MAX_AGE (100 * SECONDS_PER_MINUTE)  // older than this counts as "no data"

// ------------------------------------------------------------------ colours
static bool ink_is_white(GColor d) {
  if (s_set.ink == INK_BLACK) return false;
  if (s_set.ink == INK_WHITE) return true;
  return d.r * 30 + d.g * 59 + d.b * 11 < 110;  // 0..300
}
// Same order as ROT in tools/config.template.html: neighbours differ clearly
static const uint32_t ROT_COLOURS[10] = {0xFF5500, 0x000055, 0xFFFFAA, 0x005500, 0xFFAA00, 0x000000, 0xAA0000, 0xFFFFFF, 0x005555, 0x0055AA};
// The other 54 follow in steps of MORE_STEP through all 64, so that shades next to each other differ clearly too. As in the template.
#define MORE_STEP 25
static bool in_more(int c) { return PBL_IF_BW_ELSE(false, s_set.more[c >> 3] >> (c & 7) & 1); }
static uint8_t s_dial_now;  // the colour on show
static time_t s_due_since;  // a new colour waits for a look at the watch since then
// The colour that should be on show: the chosen one, or today's (this hour's, this week's) pick.
static uint8_t due_dial(void) {
  int n = 0;
  for (int i = 0; i < 10; i++) n += s_set.rot_set >> i & 1;
  for (int i = 0; i < 64; i++) n += in_more(i);
  if (s_set.rot == ROT_OFF || !n) return s_set.dial;
  // counted from the local date, so it needs no memory and no phone; weeks start on Monday (1 January 1970 was a Thursday)
  time_t now = time(NULL);
  int32_t hours = (now + localtime(&now)->tm_gmtoff) / 3600, days = hours / 24;
  int k = (s_set.rot == ROT_HOUR ? hours : s_set.rot == ROT_DAY ? days : (days + 3) / 7) % n;
  for (int i = 0; i < 10; i++) if ((s_set.rot_set >> i & 1) && k-- == 0) return GColorFromHEX(ROT_COLOURS[i]).argb;
  for (int i = 0; i < 64; i++) { int c = i * MORE_STEP & 63; if (in_more(c) && k-- == 0) return 0xC0 | c; }
  return s_set.dial;
}
// Fills half of the palette (0 = the look on show, 1 = the next one) for the current colour.
static void fill_look(int half) {
  GColor d = (GColor){.argb = s_dial_now | 0xC0}, ink = ink_is_white(d) ? GColorWhite : GColorBlack, *pal = s_pal + half * 8;
#if defined(PBL_BW)
  d = gcolor_equal(ink, GColorWhite) ? GColorBlack : GColorWhite;  // two looks: a white dial or a black one
#endif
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
static void draw_look(int half);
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
#if defined(PBL_BW)
    const uint8_t *next = gbitmap_get_data(s_next) + y * stride;
    for (int x = 0; x < z.w; x++, f -= fy, t -= ty) if (f >= 0 && t < 0) row[x >> 3] = (row[x >> 3] & ~(1 << (x & 7))) | (next[x >> 3] & 1 << (x & 7));
#else
    for (int x = 0; x < z.w; x++, f -= fy, t -= ty) if (f >= 0 && t < 0) row[x >> 1] |= x & 1 ? 0x08 : 0x80;
#endif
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
  if (!s_wipe) return;
  s_wipe = NULL;
  uint8_t *px = gbitmap_get_data(s_dial);
  int n = gbitmap_get_bytes_per_row(s_dial) * gbitmap_get_bounds(s_dial).size.h;
#if defined(PBL_BW)
  memcpy(px, gbitmap_get_data(s_next), n);
  gbitmap_destroy(s_next);
  s_next = NULL;
#else
  for (int i = 0; i < n; i++) px[i] &= 0x77;
#endif
  memcpy(s_pal, s_pal + 8, 8 * sizeof *s_pal);
  s_inks[0] = s_inks[1];
  if (!s_wipe_lit) tint_light();
  APP_LOG(APP_LOG_LEVEL_INFO, "wipe: %d frames, finished %d, heap free %u", s_wipe_frames, finished, (unsigned)heap_bytes_free());
  redraw();
}
static const AnimationImplementation WIPE = {.update = wipe_update};
// The new look is on show at once. Unscheduling calls wipe_done, but not when the animation has not drawn its first frame yet: then
// the minute hand would stay where the wipe began and black and white watches would lose the memory of the second bitmap.
static void wipe_stop(void) {
  Animation *a = s_wipe;
  if (!a) return;
  animation_unschedule(a);
  if (!s_wipe) return;
  wipe_done(a, false, NULL);
  animation_destroy(a);
}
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
#if defined(PBL_BW)
  if (move && s_dial) {
    free(s_frame);  // not used while the hand wipes, and the first Pebbles have no room for both
    s_frame = NULL; s_frame_ok = false;
    s_next = gbitmap_create_blank(gbitmap_get_bounds(s_dial).size, GBitmapFormat1Bit);
    if (s_next) draw_look(1); else { move = false; APP_LOG(APP_LOG_LEVEL_WARNING, "wipe: no memory, heap free %u", (unsigned)heap_bytes_free()); }
  }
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
#if defined(PBL_BW)
  if (s_next) { gbitmap_destroy(s_next); s_next = NULL; }
  draw_look(0);
#endif
  tint_light();
  redraw();
}
// The look of whatever sits at this angle on the dial: new once the hand has passed it.
static void look_at(int32_t angle) { use_look(s_wipe && ((angle - s_wipe_from) & (TRIG_MAX_ANGLE - 1)) < s_wipe_sweep); }

// The artwork is stored with a palette index in every 4 bits, see tools/bake.py. Color watches keep it like that, black and
// white ones get the finished picture. `half` as in fill_look().
static GBitmap *target(int half) {
#if defined(PBL_BW)
  if (half) return s_next;
#endif
  (void)half;
  return s_dial;
}
static void put(GBitmap *bmp, int half, int x, int y, uint8_t v) {
  uint8_t *row = gbitmap_get_data(bmp) + y * gbitmap_get_bytes_per_row(bmp);
#if defined(PBL_BW)
  GColor c = v == 0 ? s_pal[half * 8] : v < 4 ? s_inks[half] : GColorBlack;
  if (gcolor_equal(c, GColorWhite)) row[x >> 3] |= 1 << (x & 7); else row[x >> 3] &= ~(1 << (x & 7));
#else
  (void)half;
  row[x >> 1] = x & 1 ? (row[x >> 1] & 0xF0) | v : (row[x >> 1] & 0x0F) | v << 4;
#endif
}
static void load_art(int half, uint32_t res, uint32_t from, GRect r) {
  uint8_t line[PBL_DISPLAY_WIDTH / 2];
  ResHandle h = resource_get_handle(res);
  for (int y = 0; y < r.size.h; y++) {
    resource_load_byte_range(h, from + y * (r.size.w / 2), line, r.size.w / 2);
    for (int x = 0; x < r.size.w; x++) put(target(half), half, r.origin.x + x, r.origin.y + y, x & 1 ? line[x >> 1] & 15 : line[x >> 1] >> 4);
  }
}
// The subdial below the centre takes the place of the words there.
static int text_mode(int below) { return below ? s_set.low ? TEXT_OFF : s_set.words >> 4 : s_set.words & 15; }
// The wearer's own words. The settings page keeps them off the numerals, so only their print is copied.
static DEEP void load_words(int half) {
  if ((text_mode(0) != TEXT_OWN && text_mode(1) != TEXT_OWN) || !persist_exists(KEY_WORDS_ID)) return;
  uint8_t part[WORDS_PART];
  int at = 0, have = -1;
  for (int k = 0; k < 2; k++) {
    const uint8_t *b = WORDS_BOX[k];
    for (int i = 0; i < b[2] * b[3]; i++, at++) {
      if (text_mode(k) != TEXT_OWN) continue;
      int byte = at / 4;
      if (byte / WORDS_PART != have) {
        have = byte / WORDS_PART;
        memset(part, 0, sizeof part);
        persist_read_data(KEY_WORDS_PART + have, part, sizeof part);
      }
      uint8_t v = part[byte % WORDS_PART] >> (6 - 2 * (at & 3)) & 3;
      if (v) put(target(half), half, b[0] + i % b[2], b[1] + i / b[2], v);
    }
  }
}
// Reads the chosen dial into the bitmap; the right subdial has to be put back afterwards.
static void load_print(int half) {
  if (!target(half)) return;
#if defined(PEEK_H)
  if (s_peek) {
    const int w = PBL_DISPLAY_WIDTH;
    load_art(half, RESOURCE_ID_PEEK, s_set.hours * PEEK_H * w / 2, GRect(0, 0, w, PEEK_H));  // in the order of HOURS_*
    int n = s_set.hours == HOURS_NOON;
    if (s_set.zero && s_set.hours != HOURS_12) load_art(half, RESOURCE_ID_PEEKZERO, n * ZERO_H * ZERO_W / 2, GRect(ZERO_X, n ? PEEK_ZERO_NOON_Y : PEEK_ZERO_Y, ZERO_W, ZERO_H));
    return;
  }
#endif
  load_art(half, s_set.hours == HOURS_12 ? RESOURCE_ID_DIAL12 : s_set.hours == HOURS_NOON ? RESOURCE_ID_DIALNOON : RESOURCE_ID_DIAL, 0,
           GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  for (unsigned i = 0; i < ARRAY_LENGTH(WORDS); i++)
    if (text_mode(WORDS[i][0] > PBL_DISPLAY_HEIGHT / 2) != TEXT_ORIGINAL)
      for (int x = WORDS[i][1]; x < WORDS[i][2]; x++) put(target(half), half, x, WORDS[i][0], 0);
  load_words(half);
  if (!s_set.zero || s_set.hours == HOURS_12) return;
  int noon = s_set.hours == HOURS_NOON;  // the 0 is at the bottom then
  load_art(half, RESOURCE_ID_ZERO, noon * ZERO_H * ZERO_W / 2, GRect(ZERO_X, noon ? ZERO_NOON_Y : ZERO_Y, ZERO_W, ZERO_H));
}
static void load_dial(GSize size) {
#if defined(PBL_BW)
  s_dial = gbitmap_create_blank(size, GBitmapFormat1Bit);
#else
  s_dial = gbitmap_create_blank_with_palette(size, GBitmapFormat4BitPalette, s_pal, false);
#endif
  if (!s_dial) { APP_LOG(APP_LOG_LEVEL_ERROR, "dial: out of memory"); return; }
  load_print(0);
}

// What a subdial shows (SUB_*), or -1 for the seconds on the left and for nothing below. side: 0 right, 1 left, 2 below.
static int side_kind(int side) { return side == 2 ? s_set.low - 1 : side ? s_set.left - 1 : s_set.sub; }
// Copies the artwork of one subdial into the dial bitmap. Only the round part, as the corners belong to the dial.
// The date as the third dial has no ring: it is the date window itself, standing below the centre (date_up).
static bool low_date(void) { return side_kind(2) == SUB_DATE; }
static bool has_date(void) { return s_set.date || low_date(); }
static bool big_low(void) { return s_set.low && !has_date(); }
static void load_patch(int half, uint32_t res, int kind, int x0, int y0, int side, int cx, int cy, int r4) {  // centre and radius in quarter pixels
  uint8_t line[SUB_S_MAX / 2];
  ResHandle h = resource_get_handle(res);
  uint32_t row = side / 2, base = kind * row * side;
  for (int y = 0; y < side; y++) {
    resource_load_byte_range(h, base + y * row, line, row);
    for (int x = 0; x < side; x++) {
      int dx = 4 * x + 2 - cx, dy = 4 * y + 2 - cy;
      if (dx * dx + dy * dy <= r4 * r4) put(target(half), half, x0 + x, y0 + y, x & 1 ? line[x >> 1] & 15 : line[x >> 1] >> 4);
    }
  }
}
static void load_sub(int half, int side) {
  int kind = side_kind(side);
  if (!target(half) || kind < 0 || (side == 2 && low_date())) return;
  if (side == 2 && big_low() && !s_peek) {
    uint8_t line[BIG_W / 2];
    ResHandle h = resource_get_handle(RESOURCE_ID_BIG);
    for (int y = 0; y < BIG_H; y++) {
      resource_load_byte_range(h, (kind * BIG_H + y) * sizeof line, line, sizeof line);
      for (int x = 0; x < BIG_W; x++) {
        uint8_t v = x & 1 ? line[x >> 1] & 15 : line[x >> 1] >> 4;
        if (v != 15) put(target(half), half, BIG_X + x, BIG_Y + y, v);  // 15: the dial's own print stays
      }
    }
    return;
  }
  if (side == 2) {
    if (!s_peek) load_patch(half, RESOURCE_ID_LOW, kind, PBL_DISPLAY_WIDTH / 2 - LOW_HALF, PBL_DISPLAY_HEIGHT / 2 + LOW_DY - LOW_HALF, 2 * LOW_HALF, 4 * LOW_HALF, 4 * LOW_HALF, 4 * LOW_HALF - 2);
    return;
  }
  const Geometry *g = &ART->g;
#if defined(PEEK_H)
  uint32_t res = s_peek ? RESOURCE_ID_PEEKSUBS : RESOURCE_ID_SUBS;
#else
  uint32_t res = RESOURCE_ID_SUBS;
#endif
  load_patch(half, res, kind, side ? g->left_x : g->sub_x, g->sub_y, g->sub_s, 2 * g->sub_s + g->off_x, 2 * g->sub_s + g->off_y, g->sub_r4);
}
static void draw_look(int half) { load_print(half); for (int i = 0; i < 3; i++) load_sub(half, i); }

// ------------------------------------------------------------------ Timeline Quick View
static int free_h(void) { return layer_get_unobstructed_bounds(window_get_root_layer(s_win)).size.h; }
// Fits the layout to the free height. While the system slides its banner, hands and subdials glide from one layout to the other
// and the artwork is squeezed or stretched with them (draw_dial); half way it changes for the one drawn for the other shape.
static void fit_layout(void) {
  L = FULL;
#if defined(PEEK_H)
  int span = PBL_DISPLAY_HEIGHT - PEEK_H, k = PBL_DISPLAY_HEIGHT - free_h();
  if (k < 0) k = 0;
  if (k > span) k = span;
  bool peek = 2 * k > span;
  if (peek != s_peek && s_dial) {
    wipe_stop();
    s_peek = peek;
    gbitmap_set_bounds(s_dial, GRect(0, 0, PBL_DISPLAY_WIDTH, peek ? PEEK_H : PBL_DISPLAY_HEIGHT));
    draw_look(0);
  }
  int16_t *g = (int16_t *)&L.g; const int16_t *g1 = (const int16_t *)&PEEK.g;
  for (unsigned i = 0; i < sizeof L.g / sizeof *g; i++) g[i] += (g1[i] - g[i]) * k / span;
  int8_t *h = (int8_t *)&L.hour; const int8_t *h1 = (const int8_t *)&PEEK.hour;
  for (unsigned i = 0; i < 3 * sizeof(Hand); i++) h[i] += (h1[i] - h[i]) * k / span;
#endif
}
static bool settled(void) { return !s_dial || free_h() == gbitmap_get_bounds(s_dial).size.h; }
static void draw_dial(GContext *ctx, GRect b, int ub_h) {
  if (!s_dial) return;
  int h = gbitmap_get_bounds(s_dial).size.h;
  if (ub_h == h) { graphics_draw_bitmap_in_rect(ctx, s_dial, GRect(b.origin.x, b.origin.y, b.size.w, h)); return; }
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  uint16_t stride = gbitmap_get_bytes_per_row(s_dial);
  for (int y = 0; y < ub_h; y++) {
    const uint8_t *from = gbitmap_get_data(s_dial) + y * h / ub_h * stride;
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y);
#if defined(PBL_BW)
    memcpy(r.data, from, PBL_DISPLAY_WIDTH / 8);
#else
    for (int x = r.min_x; x <= r.max_x; x++) r.data[x] = s_pal[x & 1 ? from[x >> 1] & 15 : from[x >> 1] >> 4].argb;
#endif
  }
  graphics_release_frame_buffer(ctx, fb);
}

#if defined(CAPTURE)
// Capture build for the store pictures and the film: tools/capture.py sends the clock, the battery level and the colour.
static int s_cap_time = 20083624, s_cap_level = 80, s_cap_left = 50;  // levels in percent of the gauge
static int s_cap_sweep;  // degrees the minute hand is ahead of the clock, for pictures of the wipe
#endif
// ------------------------------------------------------------------ right subdial
static bool from_phone(int kind) { return (kind >= SUB_PHONE && kind <= SUB_EVENT) || kind == SUB_TEMP_C || kind == SUB_TEMP_F; }
// Hand angle. The gauges run over 240 degrees from lower left to lower right; without data the hand rests below zero.
static int32_t sub_angle(const struct tm *t, time_t now, int side) {
  int kind = side_kind(side);
  int val = -1, max = 100;
  if (kind == SUB_MINUTES) return TRIG_MAX_ANGLE * (t->tm_min % 30) / 30;
#if defined(CAPTURE)
  if (kind != SUB_MINUTES) { val = side == 1 ? s_cap_left : side == 2 ? 100 - s_cap_level : s_cap_level; if (kind == SUB_UV) max = 12; if (kind == SUB_EVENT) max = 30; }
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
  if (!dark && (PBL_IF_BW_ELSE(false, dial.r + dial.g + dial.b < 7))) shape(ctx, o, angle, slit, 3, lume);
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
  disc(ctx, o, L.g.hub_r + 1, s_face);
  disc(ctx, o, L.g.hub_r, s_ink);
  disc(ctx, o, L.g.hub_r - 2, GColorBlack);
#if defined(PBL_BW)
  disc(ctx, o, 2, GColorWhite);
#else
  disc(ctx, o, 4, GColorLightGray);
  disc(ctx, o, 2, GColorBlack);
#endif
}
// The long thin hand with its spade, at rest or running.
static void long_hand(GContext *ctx, GPoint o, int32_t angle) {
  bool brief = s_set.low && !low_date() && s_set.date && !s_peek;  // stays clear of the print on the subdial below
  const int32_t spade[3][2] = {{0, 16}, {L.g.hub_r * (brief ? 23 : 32), brief ? 40 : 48}, {L.g.hub_r * (brief ? 28 : 44), 8}};
  look_at(angle);
  graphics_context_set_fill_color(ctx, s_ink);
  if (angle == 0) graphics_fill_rect(ctx, GRect(o.x, o.y - L.g.chrono_len, 1, L.g.chrono_len), 0, GCornerNone);
  else {
    int32_t s = sin_lookup(angle), c = cos_lookup(angle);
    graphics_context_set_stroke_color(ctx, s_ink);
    graphics_context_set_stroke_width(ctx, 1);  // as thin as at rest
    graphics_draw_line(ctx, o, GPoint(o.x + L.g.chrono_len * s / TRIG_MAX_RATIO, o.y - L.g.chrono_len * c / TRIG_MAX_RATIO));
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
#define SUB_HUB PBL_IF_BW_ELSE(2, 4)
static int32_t hour_angle(const struct tm *t) {
  int turn = s_set.hours == HOURS_12 ? 720 : 1440;  // minutes in one turn of the hour hand
  int ahead = s_set.hours == HOURS_NOON ? 720 : 0;
  return TRIG_MAX_ANGLE * ((t->tm_hour * 60 + (s_set.step ? 0 : t->tm_min) + ahead) % turn) / turn;
}
// As the third dial the date window stands below the centre and the numeral at the bottom is free. Hands would hide the number
// for a while there, so for that time the window moves down to its other place, over the numeral.
static bool hides_date(const Hand *h, int32_t angle, int mday) {
  int half_w = (mday < 10 ? 5 : 10) * DATE_LINE / 16, half_h = DATE_LINE * 3 / 8;
  int32_t s = abs((int)sin_lookup(angle)), c = -cos_lookup(angle);
  for (int at = 0; at <= h->len; at += 2) {
    int w = at < h->max_at ? h->base + (h->max_w - h->base) * at / h->max_at : h->max_w + (h->tip - h->max_w) * (at - h->max_at) / (h->len - h->max_at);
    if (abs((int)(at * c / TRIG_MAX_RATIO) - DATE_UP) <= half_h && at * s / TRIG_MAX_RATIO - w / 2 - 1 <= half_w) return true;
  }
  return false;
}
static bool date_up(const struct tm *t, int ub_h) {
  if (!low_date()) return false;
#if defined(PEEK_H)
  if (ub_h <= PEEK_H) return false;  // Quick View has no room for both
#endif
  return !hides_date(&FULL.hour, hour_angle(t), t->tm_mday) && !hides_date(&FULL.minute, TRIG_MAX_ANGLE * t->tm_min / 60, t->tm_mday);
}
static void date_window(GContext *ctx, GPoint o, int mday, int y);
static DEEP void paint_hands(GContext *ctx, GRect b, GPoint o, int ub_h) {
  time_t now = time(NULL);
  struct tm t = clock_now(now);
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  draw_dial(ctx, b, ub_h);
  bool up = date_up(&t, ub_h);
  if (up) {
    int y = DATE_UP;
#if defined(PEEK_H)
    y += (PEEK.g.date_y - DATE_UP) * (PBL_DISPLAY_HEIGHT - ub_h) / (PBL_DISPLAY_HEIGHT - PEEK_H);
#endif
    date_window(ctx, o, t.tm_mday, y);
  } else if (has_date() && s_set.hours == HOURS_12) {  // the numerals of this dial sit further in, so the 6 would show above the window
    look_at(TRIG_MAX_ANGLE / 2);
    graphics_context_set_fill_color(ctx, s_face);
    graphics_fill_rect(ctx, GRect(o.x - L.g.date_w / 2, o.y + L.g.date_y - L.g.date_h / 2 - 2, L.g.date_w, 2), 0, GCornerNone);
  }

  GColor lume = PBL_IF_BW_ELSE(GColorWhite, GColorPastelYellow);
  // totalisers: running seconds on the left, the chosen reading on the right
  GPoint l = GPoint(o.x - L.g.sub_dx, o.y + L.g.sub_dy), r = GPoint(o.x + L.g.sub_dx, o.y + L.g.sub_dy);
  int32_t sa = side_kind(1) < 0 ? second_angle(&t) : sub_angle(&t, now, 1), ma = sub_angle(&t, now, 0);
  look_at(TRIG_MAX_ANGLE * 3 / 4);
  if (side_kind(1) == SUB_DATE) day_number(ctx, GPoint(l.x, l.y), t.tm_mday);
  else { leaf(ctx, l, sa, &L.small, 1, s_face, lume); disc(ctx, l, SUB_HUB, s_ink); }
  look_at(TRIG_MAX_ANGLE / 4);
  if (side_kind(0) == SUB_DATE) day_number(ctx, GPoint(r.x, r.y), t.tm_mday);
  else { leaf(ctx, r, ma, &L.small, 1, s_face, lume); disc(ctx, r, SUB_HUB, s_ink); }

  if (side_kind(2) >= 0 && !low_date() && !s_peek) {
    GPoint c = GPoint(o.x, o.y + (big_low() ? BIG_DY : LOW_DY) * ub_h / PBL_DISPLAY_HEIGHT);
    look_at(TRIG_MAX_ANGLE / 2);
    leaf(ctx, c, sub_angle(&t, now, 2), big_low() ? &L.small : &LOW_HAND, 1, s_face, lume);
    disc(ctx, c, SUB_HUB, s_ink);
  }

  // the chronograph hand lies under the main hands so it never cuts them
  if (s_set.chrono == CHRONO_REST) long_hand(ctx, o, 0);

  int32_t ha = hour_angle(&t), mina = TRIG_MAX_ANGLE * t.tm_min / 60;
  look_at(ha);
  leaf(ctx, o, ha, &L.hour, 2, s_face, lume);
#if defined(CAPTURE)
  mina += TRIG_MAX_ANGLE * s_cap_sweep / 360;
#endif
  if (s_wipe) mina = s_wipe_from + s_wipe_sweep;
  use_look(s_wipe != NULL);  // the wiping hand and the hub already wear the new colour
  leaf(ctx, o, mina, &L.minute, 2, s_face, lume);
  if (has_date() && !up) date_window(ctx, o, t.tm_mday, L.g.date_y);
}
// Date window in place of the numeral at the bottom. The hour hand never reaches it and it is drawn over the minute hand, so the
// date can be read around half past as well.
static DEEP void date_window(GContext *ctx, GPoint o, int mday, int y) {
  char d[4];
  snprintf(d, sizeof d, "%d", mday);
  look_at(TRIG_MAX_ANGLE / 2);
  GRect w = GRect(o.x - L.g.date_w / 2, o.y + y - L.g.date_h / 2, L.g.date_w, L.g.date_h);
  graphics_context_set_fill_color(ctx, s_ink);
  graphics_fill_rect(ctx, w, 3, GCornersAll);
  graphics_context_set_fill_color(ctx, gcolor_equal(s_ink, GColorWhite) ? GColorBlack : GColorWhite);
  graphics_fill_rect(ctx, grect_inset(w, GEdgeInsets(2)), 2, GCornersAll);
  graphics_context_set_text_color(ctx, s_ink);
  GSize ts = graphics_text_layout_get_content_size(d, s_date_font, GRect(0, 0, 80, 40), GTextOverflowModeWordWrap, GTextAlignmentCenter);
  graphics_draw_text(ctx, d, s_date_font, GRect(w.origin.x - 10, w.origin.y + (L.g.date_h - ts.h) / 2 - DATE_LINE / 12 - 1, L.g.date_w + 20, ts.h + 6),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}
// Paints the whole face with its centre at o; b is the full screen in the same coordinates.
static void paint(GContext *ctx, GRect b, GPoint o, int ub_h) {
  paint_hands(ctx, b, o, ub_h);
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
// Bytes in one row of the screen: a byte holds one pixel, or eight on black and white.
#define ROW_BYTES(fb, r) PBL_IF_BW_ELSE((r).min_x + gbitmap_get_bytes_per_row(fb), (r).max_x - (r).min_x + 1)
static bool frame_copy(GContext *ctx, bool save) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return false;
  int h = gbitmap_get_bounds(fb).size.h, n = 0;
  if (!s_frame) {
    for (int y = 0; y < h; y++) { GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y); n += ROW_BYTES(fb, r); }
    s_frame = malloc(n);
  }
  uint8_t *p = s_frame;
  for (int y = 0; y < h && s_frame; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y);
    n = ROW_BYTES(fb, r);
    if (save) memcpy(p, r.data + r.min_x, n); else memcpy(r.data + r.min_x, p, n);
    p += n;
  }
  graphics_release_frame_buffer(ctx, fb);
  return s_frame != NULL;
}
#if defined(SELFTEST)
// Development check: a frame made from the copy must equal the same second painted in full.
static uint32_t s_hash;
static int s_hash_h;  // Quick View may reshape the dial between the two frames
static bool s_check;
#define SIDE (PBL_DISPLAY_WIDTH > PBL_DISPLAY_HEIGHT ? PBL_DISPLAY_WIDTH : PBL_DISPLAY_HEIGHT)
static uint32_t s_rows[2][SIDE], s_cols[2][SIDE];  // to say where the frames differ
static uint32_t frame_hash(GContext *ctx, int k) {
  for (int i = 0; i < SIDE; i++) s_rows[k][i] = s_cols[k][i] = 7;
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  uint32_t q = 2166136261u;
  for (int y = 0; fb && y < gbitmap_get_bounds(fb).size.h; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(fb, y);
    for (int x = r.min_x; x < r.min_x + ROW_BYTES(fb, r); x++) {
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
static GPoint middle(void) { return GPoint(PBL_DISPLAY_WIDTH / 2, free_h() / 2); }
static void update_proc(Layer *layer, GContext *ctx) {
#if defined(PROFILE)
  s_t0 = ms_now();
#endif
  // The copy is good for its own minute only. The tick alone can't tell: the first one after a subscription reports no changed
  // units, so when it falls on a full minute the hands would stand still while the seconds run.
  time_t min = time(NULL) / SECONDS_PER_MINUTE;
  s_quick = s_ticking && !s_wipe && s_frame_ok && min == s_frame_min && frame_copy(ctx, false);
  if (s_quick) return;  // the layers above add the seconds
  paint(ctx, layer_get_bounds(layer), middle(), free_h());
  s_frame_min = min;
  s_frame_ok = s_ticking && !s_wipe && settled() && frame_copy(ctx, true);
}
static void seconds_proc(Layer *layer, GContext *ctx) {
  if (!s_quick || s_set.left) return;
  GRect f = layer_get_frame(layer), b = layer_get_bounds(window_get_root_layer(s_win));
  b.origin = GPoint(-f.origin.x, -f.origin.y);
  GPoint o = middle();
  paint(ctx, b, GPoint(o.x - f.origin.x, o.y - f.origin.y), free_h());
}
// Clipping softens a hand differently right at the subdial layer's edge, so its outermost pixels come from the copy.
static void mend_edge(GContext *ctx) {
#if !defined(PBL_BW)  // nothing is softened there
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
#endif
}
static void over_proc(Layer *layer, GContext *ctx) {
  (void)layer;
  if (s_quick && !s_set.left) mend_edge(ctx);
  if (s_set.chrono == CHRONO_SECONDS) {
    time_t now = time(NULL);
    struct tm t = clock_now(now);
    GPoint o = middle();
    long_hand(ctx, o, second_angle(&t));
    hub(ctx, o);
  }
#if defined(PROFILE)
  if (!s_wipe) spent(s_quick);
#endif
#if defined(SELFTEST)
  if (s_quick && time(NULL) % 3 == 0) { s_hash = frame_hash(ctx, 0); s_hash_h = free_h(); app_timer_register(30, check_later, NULL); }
  if (s_quick || !s_check) return;
  s_check = false;
  if (s_hash_h != free_h() || s_wipe) return;
  bool same = frame_hash(ctx, 1) == s_hash;
  int x0 = 999, x1 = -1, y0 = 999, y1 = -1;
  for (int i = 0; i < SIDE; i++) {
    if (s_rows[0][i] != s_rows[1][i]) { if (i < y0) y0 = i; y1 = i; }
    if (s_cols[0][i] != s_cols[1][i]) { if (i < x0) x0 = i; x1 = i; }
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "selftest: %s x %d-%d y %d-%d", same ? "same" : "DIFFERENT", x0, x1, y0, y1);
#endif
}
static void place_seconds(void) {
  GPoint o = middle();
  int d = L.g.sub_s;
  layer_set_frame(s_secs, GRect(o.x - L.g.sub_dx - d / 2, o.y + L.g.sub_dy - d / 2, d, d));
  layer_set_bounds(s_secs, GRect(0, 0, d, d));
}

// ------------------------------------------------------------------ time and seconds
static void set_tick(void);
static void tint_light(void);
static void say_hello(void *d);
// Asks the phone for a fresh reading now and then; the answer also carries the settings.
static void ask_phone(const struct tm *t) {
  int every = 0;
  for (int i = 0; i < 3; i++) {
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
static void accel_handler(AccelData *data, uint32_t num) {
  for (uint32_t i = 0; i < num; i++) {
    if (look_shaken(&data[i])) continue;
    LookEvent e = look_feed(data[i].x, data[i].y, data[i].z);
    if (e == LOOK_STARTED) {
#if defined(PROFILE)
      APP_LOG(APP_LOG_LEVEL_INFO, "look");
#endif
      if (!s_set.no_lamp) look_light();
      glance();
    } else if (e == LOOK_ENDED && s_run_left > 0) {  // lowering the arm stops the seconds at once
      s_run_left = 0; set_tick(); redraw();
    }
  }
  look_pace();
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
__attribute__((unused)) static void light_handler(bool on) {  // the first Pebbles have no such event
#if defined(PROFILE)
  APP_LOG(APP_LOG_LEVEL_INFO, "light %s", on ? "on" : "off");
#endif
  if (on) { tint_light(); glance(); }  // a notification resets the tint
}
static void focus_handler(bool in) { if (in) tint_light(); }
static void apply_triggers(void) {
  accel_data_service_unsubscribe();
  backlight_service_unsubscribe();
  bool looks = (s_set.secs == SECS_GLANCE && has_seconds()) || s_set.rot != ROT_OFF;
  if (looks || !s_set.no_lamp) {
    look_subscribe(accel_handler);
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
  if (s_set.hours > HOURS_NOON) s_set.hours = HOURS_24;
  if (s_set.no_lamp > 1) s_set.no_lamp = 0;
  if (s_set.zero > 1) s_set.zero = 0;
  if ((s_set.words & 15) > TEXT_OWN || s_set.words >> 4 > TEXT_OWN) s_set.words = 0;
  if (s_set.low > SUB_COUNT) s_set.low = 0;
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
// One part of the wearer's own words. They arrive in order; the last part makes them valid and shows them.
static bool words_part(DictionaryIterator *it) {
  static int next;
  Tuple *id = dict_find(it, MESSAGE_KEY_W_ID), *n = dict_find(it, MESSAGE_KEY_W_PART), *d = dict_find(it, MESSAGE_KEY_W_DATA);
  if (!id || !n || !d) return false;
  int part = n->value->int32;
  if (part == 0) { persist_delete(KEY_WORDS_ID); next = 0; }
  if (part != next || d->type != TUPLE_BYTE_ARRAY || d->length > WORDS_PART || persist_write_data(KEY_WORDS_PART + part, d->value->data, d->length) < 0) { next = -1; return true; }
  next++;
  if (next * WORDS_PART < WORDS_BYTES) return true;
  persist_write_int(KEY_WORDS_ID, id->value->int32);
  APP_LOG(APP_LOG_LEVEL_INFO, "words: %d parts, id %d", next, (int)id->value->int32);
  wipe_stop();
  draw_look(0);
  redraw();
  return true;
}
static void inbox(DictionaryIterator *it, void *ctx) {
  (void)ctx;
  Tuple *t;
#if defined(CAPTURE)
  if (!(t = dict_find(it, MESSAGE_KEY_P_EVENT))) return;
  s_cap_time = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_P_VAL))) s_cap_level = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_L_VAL))) s_cap_left = t->value->int32;
  if ((t = dict_find(it, MESSAGE_KEY_B_VAL))) s_cap_sweep = t->value->int32;
  redraw();
  app_timer_register(90, capture_drawn, NULL);
#endif
  if (words_part(it)) return;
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
  if ((t = dict_find(it, MESSAGE_KEY_S_MORE)) && t->type == TUPLE_BYTE_ARRAY && t->length == sizeof s_set.more) { memcpy(s_set.more, t->value->data, sizeof s_set.more); any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_LEFT))) { s_set.left = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_LOW))) { s_set.low = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_HOURS))) { s_set.hours = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_ZERO))) { s_set.zero = t->value->int32 != 0; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_WORDS))) { s_set.words = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_LIGHT))) { s_set.light = t->value->int32; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_LAMP))) { s_set.no_lamp = t->value->int32 == 0; any = true; }
  if ((t = dict_find(it, MESSAGE_KEY_S_SUB))) { s_set.sub = t->value->int32; any = true; }
#if !defined(CAPTURE)
  const uint32_t keys[3][3] = {{MESSAGE_KEY_P_KIND, MESSAGE_KEY_P_VAL, MESSAGE_KEY_P_EVENT}, {MESSAGE_KEY_L_KIND, MESSAGE_KEY_L_VAL, MESSAGE_KEY_L_EVENT},
    {MESSAGE_KEY_B_KIND, MESSAGE_KEY_B_VAL, MESSAGE_KEY_B_EVENT}};
  for (int i = 0; i < 3; i++) {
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
  APP_LOG(APP_LOG_LEVEL_INFO, "settings: dial %02x ink %d date %d secs %d chrono %d sub %d hours %d zero %d words %d low %d", s_set.dial, s_set.ink, s_set.date, s_set.secs, s_set.chrono, s_set.sub, s_set.hours, s_set.zero, s_set.words, s_set.low);
  if (old.sub != s_set.sub || old.hours != s_set.hours || old.zero != s_set.zero || old.words != s_set.words || old.left != s_set.left || old.low != s_set.low || (s_set.low && old.date != s_set.date)) {
    wipe_stop();
    draw_look(0);
  }
  apply_triggers();
  change_colours(true);
  redraw();
}
#endif
static void say_hello(void *d) {
  (void)d;
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) == APP_MSG_OK) { dict_write_int32(out, MESSAGE_KEY_HELLO, persist_exists(KEY_WORDS_ID) ? persist_read_int(KEY_WORDS_ID) : 0); app_message_outbox_send(); }
}
static void battery_handler(BatteryChargeState c) { (void)c; if (side_kind(0) == SUB_BATTERY || side_kind(1) == SUB_BATTERY || side_kind(2) == SUB_BATTERY) redraw(); }
static void refit(void) {
  fit_layout(); place_seconds(); redraw();
#if defined(PROFILE)
  APP_LOG(APP_LOG_LEVEL_INFO, "free height %d", free_h());
#endif
}
__attribute__((unused)) static void ub_change(AnimationProgress p, void *ctx) { (void)p; (void)ctx; refit(); }
__attribute__((unused)) static void ub_done(void *ctx) { (void)ctx; refit(); }

static void win_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);
  load_dial(b.size);
  for (int i = 0; i < 3; i++) load_sub(0, i);
  fit_layout();
  s_canvas = layer_create(b);
  layer_set_update_proc(s_canvas, update_proc);
  layer_add_child(root, s_canvas);
  s_secs = layer_create(GRect(0, 0, FULL.g.sub_s, FULL.g.sub_s));
  layer_set_update_proc(s_secs, seconds_proc);
  layer_add_child(s_canvas, s_secs);
  s_over = layer_create(b);
  layer_set_update_proc(s_over, over_proc);
  layer_add_child(s_canvas, s_over);
  place_seconds();
}
#if defined(SELFTEST) && !defined(PBL_PLATFORM_EMERY) && !defined(PBL_PLATFORM_GABBRO)
// Development check: wipes back and forth between a light and a dark dial.
static void flip(void *d) {
  (void)d;
  s_set.dial = ink_is_white((GColor){.argb = s_set.dial}) ? GColorOrangeARGB8 : GColorOxfordBlueARGB8;
  change_colours(true); glance();
  app_timer_register(7000, flip, NULL);
}
#endif
static void win_unload(Window *w) { (void)w; wipe_stop(); free(s_frame); layer_destroy(s_over); layer_destroy(s_secs); layer_destroy(s_canvas); if (s_dial) gbitmap_destroy(s_dial); }

int main(void) {
  int size = persist_get_size(KEY_SETTINGS);
  if (size == (int)sizeof s_set || size == (int)offsetof(Settings, more) || size == (int)offsetof(Settings, low) || size == (int)offsetof(Settings, zero) || size == (int)offsetof(Settings, left)) persist_read_data(KEY_SETTINGS, &s_set, size);
#if defined(TEST_DIAL)
#if !defined(TEST_HOURS)
#define TEST_HOURS 0
#endif
#if !defined(TEST_NO_WORDS)
#define TEST_NO_WORDS 0
#endif
#if !defined(TEST_NO_DATE)
#define TEST_NO_DATE 0
#endif
#if !defined(TEST_LOW)
#define TEST_LOW 0
#endif
  s_set = (Settings){.low = TEST_LOW, .hours = TEST_HOURS, .words = TEST_NO_WORDS ? TEXT_OFF << 4 | TEXT_OFF : 0, .dial = GColorFromHEX(TEST_DIAL).argb, .date = !TEST_NO_DATE, .secs = SECS_GLANCE, .chrono = 1, .sub = TEST_SUB};
#endif
  sanitise();
  s_dial_now = due_dial();
#if defined(PROFILE)
  APP_LOG(APP_LOG_LEVEL_INFO, "start: %d saved bytes, dial %02x rot %d set %03x more %02x..%02x hours %d low %d on show %02x", size, s_set.dial, s_set.rot, s_set.rot_set, s_set.more[0], s_set.more[7], s_set.hours, s_set.low, s_dial_now);
#endif
  fill_look(0);
  s_date_font = fonts_load_custom_font(resource_get_handle(DATE_FONT));
  s_win = window_create();
  window_set_window_handlers(s_win, (WindowHandlers){.load = win_load, .unload = win_unload});
  window_stack_push(s_win, false);
  apply_triggers();
  glance();
  battery_state_service_subscribe(battery_handler);
#if defined(SELFTEST) && !defined(PBL_PLATFORM_EMERY) && !defined(PBL_PLATFORM_GABBRO)
  app_timer_register(6000, flip, NULL);
#endif
  app_focus_service_subscribe_handlers((AppFocusHandlers){.did_focus = focus_handler});
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){.change = ub_change, .did_change = ub_done}, NULL);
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
