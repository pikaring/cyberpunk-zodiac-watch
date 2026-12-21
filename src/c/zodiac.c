#include <pebble.h>

// ---------------------------------------------------------------------------
// Cyberpunk Zodiac - Pebble Round 2 (gabbro, 260x260)
//
//   outer ring : 60 ticks that fill up in cyan. Which clock they follow is a setting:
//                  TIME     the minutes of the current hour (default)
//                  POMODORO work / rest timer; the ring fills as the phase runs
//                  DAY      timeline wake -> work -> lunch -> work -> rest -> sleep;
//                           the ring fills as the current phase runs
//                The next tick blinks in magenta once a second
//   inner ring : 12 arcs with the 12 zodiac hours (子 = 23:00-01:00, 丑 = 01:00-03:00 ...).
//                The current one is a thick magenta arc with a white character
//   centre     : battery, time, date, tagline
// ---------------------------------------------------------------------------

#define TAGLINE_1 "MIDNIGHT COURIER"
#define TAGLINE_2 "2078"

// Palette (all on the 64-colour palette)
#define COL_RING    GColorMidnightGreen   // (0,85,85)    ring frame, inner arcs
#define COL_TEAL    GColorTiffanyBlue     // (0,170,170)  zodiac characters, hour ticks
#define COL_PINK    GColorShockingPink    // (255,0,170)  current-hour arc, rule, low battery
#define COL_CYAN    GColorCyan            // (0,255,255)  date, lit ticks
#define COL_AMBER   GColorChromeYellow    // (255,170,0)  logo, battery 16-30%
#define COL_GRAY    GColorDarkGray        // (85,85,85)   minute ticks

// Zodiac characters sit on a circle of this radius around the screen centre (130, 130).
// They are brush-style images (Yuji Boku, 3 levels: clear, dark teal, teal) made by
// tools/make_kanji_images.py. Each image has the centre of its glyph's outline at the
// centre of the image, so an image is drawn with its centre on the circle.
#define ZODIAC_RADIUS 90
#define KANJI_SIZE 26

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_font_time, s_font_date, s_font_small, s_font_tiny;
// time: Orbitron Bold 42, date: 15, battery and timer: 11, logo: 9 (the "I" has extra side bearing so that it does not merge with its neighbours)
static GBitmap *s_kanji[12];
// Palette of each image: as loaded (teal), and recoloured for the current zodiac hour (white).
static GColor s_kanji_pal_dim[12][4], s_kanji_pal_lit[12][4];
static int s_battery = 100;
static bool s_charging = false;
static bool s_blink = false;

// --- settings (from the config page) ---
enum { MODE_TIME = 0, MODE_POMODORO, MODE_DAY };
typedef enum { PHASE_WORK, PHASE_REST, PHASE_SLEEP } Phase;

static int s_mode = MODE_TIME;
enum { ZODIAC_CLOCK = 0, ZODIAC_TRADITIONAL };
static int s_zodiac = ZODIAC_CLOCK;
static int s_pomo_work_sec = 25 * 60;
static int s_pomo_rest_sec = 5 * 60;
// DAY timeline, minutes from midnight
static int s_wake_m = 6 * 60;
static int s_work_start_m = 8 * 60 + 45;
static int s_lunch_start_m = 12 * 60;
static int s_lunch_end_m = 13 * 60;
static int s_work_end_m = 17 * 60 + 15;
static int s_sleep_m = 23 * 60 + 30;

// --- timer state (POMODORO / DAY) ---
static Phase s_phase = PHASE_WORK;
static time_t s_pomo_target = 0;
static int s_total_sec = 25 * 60;
static int s_remaining_sec = 25 * 60;

static const char *const WEEKDAY[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};


// --- timer logic -----------------------------------------------------------------

static void restart_pomodoro(void) {
  s_phase = PHASE_WORK;
  s_total_sec = s_pomo_work_sec;
  s_remaining_sec = s_pomo_work_sec;
  s_pomo_target = time(NULL) + s_pomo_work_sec;
}

// Returns true when the phase changed
static bool evaluate_pomodoro(void) {
  time_t now = time(NULL);
  int remaining = (int)(s_pomo_target - now);
  if (remaining > 0) {
    s_remaining_sec = remaining;
    return false;
  }
  if (s_phase == PHASE_WORK) {
    s_phase = PHASE_REST;
    s_total_sec = s_pomo_rest_sec;
  } else {
    s_phase = PHASE_WORK;
    s_total_sec = s_pomo_work_sec;
  }
  s_pomo_target = now + s_total_sec;
  s_remaining_sec = s_total_sec;
  return true;
}

// The wake-up time is minute 0 of a 1440-minute day. Returns true when the phase changed.
static bool evaluate_day(struct tm *t) {
  Phase before = s_phase;
  int cur = (t->tm_hour * 60 + t->tm_min - s_wake_m + 1440) % 1440;
  int start = (s_work_start_m - s_wake_m + 1440) % 1440;
  int l_start = (s_lunch_start_m - s_wake_m + 1440) % 1440;
  int l_end = (s_lunch_end_m - s_wake_m + 1440) % 1440;
  int end = (s_work_end_m - s_wake_m + 1440) % 1440;
  int sleep = (s_sleep_m - s_wake_m + 1440) % 1440;

  int from = 0, to = 1440;
  if (cur < start)        { s_phase = PHASE_REST;  from = 0;       to = start; }
  else if (cur < l_start) { s_phase = PHASE_WORK;  from = start;   to = l_start; }
  else if (cur < l_end)   { s_phase = PHASE_REST;  from = l_start; to = l_end; }
  else if (cur < end)     { s_phase = PHASE_WORK;  from = l_end;   to = end; }
  else if (cur < sleep)   { s_phase = PHASE_REST;  from = end;     to = sleep; }
  else                    { s_phase = PHASE_SLEEP; from = sleep;   to = 1440; }

  s_remaining_sec = (to - cur) * 60 - t->tm_sec;
  if (s_remaining_sec < 0) s_remaining_sec = 0;
  s_total_sec = (to - from) * 60;
  if (s_total_sec < 1) s_total_sec = 1;
  return s_phase != before;
}

static void evaluate_timer(struct tm *t, bool vibrate) {
  bool changed = false;
  if (s_mode == MODE_POMODORO) {
    changed = evaluate_pomodoro();
  } else if (s_mode == MODE_DAY) {
    changed = evaluate_day(t);
  }
  if (changed && vibrate) vibes_long_pulse();
}

static GColor phase_color(void) {
  if (s_phase == PHASE_REST) return GColorVividViolet;
  if (s_phase == PHASE_SLEEP) return GColorBlueMoon;
  return GColorCyan;
}

// Point at `angle` (clockwise from 12 o'clock) and distance r from c
static GPoint polar(GPoint c, int32_t angle, int r) {
  return GPoint(c.x + sin_lookup(angle) * r / TRIG_MAX_RATIO,
                c.y - cos_lookup(angle) * r / TRIG_MAX_RATIO);
}

static void dial_update_proc(Layer *layer, GContext *ctx) {
  const GRect b = layer_get_bounds(layer);
  const GPoint c = GPoint(b.size.w / 2, b.size.h / 2);
  const int radius = b.size.w / 2;

  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  const int cur_min = t->tm_min;

  // Ring: `ring_pos` ticks are lit and the tick at ring_pos blinks (none when it is 60)
  int ring_pos = cur_min;
  GColor lit_color = GColorCyan;
  if (s_mode != MODE_TIME) {
    int elapsed = s_total_sec - s_remaining_sec;
    if (elapsed < 0) elapsed = 0;
    ring_pos = elapsed >= s_total_sec ? 60 : elapsed * 60 / s_total_sec;
    lit_color = phase_color();
  }
  // ZODIAC_CLOCK: the sign under the hour hand of a 12-hour dial (0 and 12 = 子, 1 and 13 = 丑 ...).
  // ZODIAC_TRADITIONAL: the old two-hour periods (23-01 = 子, 11-13 = 午 ...).
  const int cur_branch = s_zodiac == ZODIAC_TRADITIONAL ? ((t->tm_hour + 1) / 2) % 12 : t->tm_hour % 12;

  const GColor DIM = COL_RING;
  const GColor PINK = COL_PINK;

  // 1) outer ring: frame + 60 minute ticks
  graphics_context_set_stroke_color(ctx, DIM);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_circle(ctx, c, radius - 3);
  for (int m = 0; m < 60; m++) {
    int32_t ang = TRIG_MAX_ANGLE * m / 60;
    bool major = (m % 5 == 0);
    int r_out = radius - 8;
    int r_in = r_out - (major ? 14 : 7);
    if (m == ring_pos) {
      graphics_context_set_stroke_color(ctx, s_blink ? GColorWhite : PINK);
      graphics_context_set_stroke_width(ctx, 3);
      graphics_draw_line(ctx, polar(c, ang, r_in - 2), polar(c, ang, r_out + 2));
      continue;
    }
    bool lit = m < ring_pos;
    graphics_context_set_stroke_width(ctx, (major || lit) ? 2 : 1);
    graphics_context_set_stroke_color(ctx, lit ? lit_color : (major ? COL_TEAL : COL_GRAY));
    graphics_draw_line(ctx, polar(c, ang, r_in), polar(c, ang, r_out));
  }

  // 2) inner ring: 12 arcs, one per zodiac hour, centred on the characters
  GRect inner = grect_crop(b, radius - 103);
  for (int i = 0; i < 12; i++) {
    int32_t mid = TRIG_MAX_ANGLE * i / 12;
    int32_t half = DEG_TO_TRIGANGLE(i == cur_branch ? 13 : 11);
    graphics_context_set_stroke_width(ctx, i == cur_branch ? 5 : 2);
    graphics_context_set_stroke_color(ctx, i == cur_branch ? PINK : DIM);
    graphics_draw_arc(ctx, inner, GOvalScaleModeFitCircle, mid - half, mid + half);
  }

  // 3) the 12 characters
  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  for (int i = 0; i < 12; i++) {
    if (!s_kanji[i]) continue;
    GColor *pal = gbitmap_get_palette(s_kanji[i]);
    if (pal) {
      memcpy(pal, i == cur_branch ? s_kanji_pal_lit[i] : s_kanji_pal_dim[i], sizeof(GColor) * 4);
    }
    GPoint p = polar(c, TRIG_MAX_ANGLE * i / 12, ZODIAC_RADIUS);
    graphics_draw_bitmap_in_rect(ctx, s_kanji[i],
                                 GRect(p.x - KANJI_SIZE / 2, p.y - KANJI_SIZE / 2, KANJI_SIZE, KANJI_SIZE));
  }
  graphics_context_set_compositing_mode(ctx, GCompOpAssign);

  // 4) battery
  char buf[24];
  if (s_charging) {
    snprintf(buf, sizeof(buf), "CHG %d%%", s_battery);
  } else {
    snprintf(buf, sizeof(buf), "BAT %d%%", s_battery);
  }
  graphics_context_set_text_color(ctx, GColorLightGray);
  graphics_draw_text(ctx, buf, s_font_small, GRect(c.x - 45, 53, 90, 16),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  GRect bar = GRect(c.x - 30, 72, 60, 6);
  graphics_context_set_stroke_color(ctx, GColorDarkGray);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_rect(ctx, bar);
  graphics_context_set_fill_color(ctx, s_battery >= 31 ? COL_TEAL : (s_battery >= 16 ? COL_AMBER : COL_PINK));
  graphics_fill_rect(ctx, GRect(bar.origin.x + 1, bar.origin.y + 1,
                                (bar.size.w - 2) * s_battery / 100, bar.size.h - 2),
                     0, GCornerNone);

  // 5) time, magenta line, date, tagline
  strftime(buf, sizeof(buf), clock_is_24h_style() ? "%H:%M" : "%I:%M", t);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, buf, s_font_time, GRect(0, 85, b.size.w, 56),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  graphics_context_set_stroke_color(ctx, PINK);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_line(ctx, GPoint(c.x - 52, 141), GPoint(c.x + 52, 141));

  snprintf(buf, sizeof(buf), "%s %d.%02d", WEEKDAY[t->tm_wday], t->tm_mon + 1, t->tm_mday);
  graphics_context_set_text_color(ctx, COL_CYAN);
  graphics_draw_text(ctx, buf, s_font_date, GRect(0, 143, b.size.w, 28),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  if (s_mode == MODE_TIME) {
    // Logo on two lines, so that it stays clear of 申 and 辰 on either side
    graphics_context_set_text_color(ctx, COL_AMBER);
    graphics_draw_text(ctx, TAGLINE_1, s_font_tiny, GRect(0, 172, b.size.w, 12),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    graphics_draw_text(ctx, TAGLINE_2, s_font_tiny, GRect(0, 183, b.size.w, 12),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  } else {
    static const char *const LABEL[3] = {"WORK", "REST", "SLEEP"};
    int h = s_remaining_sec / 3600, m = (s_remaining_sec % 3600) / 60, sec = s_remaining_sec % 60;
    if (h > 0) {
      snprintf(buf, sizeof(buf), "%s %dH%02dM", LABEL[s_phase], h, m);
    } else {
      snprintf(buf, sizeof(buf), "%s %02d:%02d", LABEL[s_phase], m, sec);
    }
    graphics_context_set_text_color(ctx, phase_color());
    graphics_draw_text(ctx, buf, s_font_small, GRect(0, 174, b.size.w, 16),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_blink = !s_blink;
  evaluate_timer(tick_time, true);
  layer_mark_dirty(s_dial_layer);
}

static void battery_handler(BatteryChargeState state) {
  s_battery = state.charge_percent;
  s_charging = state.is_charging;
  layer_mark_dirty(s_dial_layer);
}


// --- settings --------------------------------------------------------------------

static void load_settings(void) {
  if (persist_exists(MESSAGE_KEY_KEY_MODE))             s_mode = persist_read_int(MESSAGE_KEY_KEY_MODE);
  if (persist_exists(MESSAGE_KEY_KEY_WORK_SEC))         s_pomo_work_sec = persist_read_int(MESSAGE_KEY_KEY_WORK_SEC);
  if (persist_exists(MESSAGE_KEY_KEY_REST_SEC))         s_pomo_rest_sec = persist_read_int(MESSAGE_KEY_KEY_REST_SEC);
  if (persist_exists(MESSAGE_KEY_KEY_TIME_WAKE))        s_wake_m = persist_read_int(MESSAGE_KEY_KEY_TIME_WAKE);
  if (persist_exists(MESSAGE_KEY_KEY_TIME_START))       s_work_start_m = persist_read_int(MESSAGE_KEY_KEY_TIME_START);
  if (persist_exists(MESSAGE_KEY_KEY_TIME_LUNCH_START)) s_lunch_start_m = persist_read_int(MESSAGE_KEY_KEY_TIME_LUNCH_START);
  if (persist_exists(MESSAGE_KEY_KEY_TIME_LUNCH_END))   s_lunch_end_m = persist_read_int(MESSAGE_KEY_KEY_TIME_LUNCH_END);
  if (persist_exists(MESSAGE_KEY_KEY_TIME_END))         s_work_end_m = persist_read_int(MESSAGE_KEY_KEY_TIME_END);
  if (persist_exists(MESSAGE_KEY_KEY_TIME_SLEEP))       s_sleep_m = persist_read_int(MESSAGE_KEY_KEY_TIME_SLEEP);
  if (persist_exists(MESSAGE_KEY_KEY_ZODIAC))           s_zodiac = persist_read_int(MESSAGE_KEY_KEY_ZODIAC);
  if (s_mode < MODE_TIME || s_mode > MODE_DAY) s_mode = MODE_TIME;
  if (s_zodiac != ZODIAC_TRADITIONAL) s_zodiac = ZODIAC_CLOCK;
  if (s_pomo_work_sec < 60) s_pomo_work_sec = 25 * 60;
  if (s_pomo_rest_sec < 60) s_pomo_rest_sec = 5 * 60;
}

static void save_settings(void) {
  persist_write_int(MESSAGE_KEY_KEY_MODE, s_mode);
  persist_write_int(MESSAGE_KEY_KEY_WORK_SEC, s_pomo_work_sec);
  persist_write_int(MESSAGE_KEY_KEY_REST_SEC, s_pomo_rest_sec);
  persist_write_int(MESSAGE_KEY_KEY_TIME_WAKE, s_wake_m);
  persist_write_int(MESSAGE_KEY_KEY_TIME_START, s_work_start_m);
  persist_write_int(MESSAGE_KEY_KEY_TIME_LUNCH_START, s_lunch_start_m);
  persist_write_int(MESSAGE_KEY_KEY_TIME_LUNCH_END, s_lunch_end_m);
  persist_write_int(MESSAGE_KEY_KEY_TIME_END, s_work_end_m);
  persist_write_int(MESSAGE_KEY_KEY_TIME_SLEEP, s_sleep_m);
  persist_write_int(MESSAGE_KEY_KEY_ZODIAC, s_zodiac);
}

static void inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_MODE)))             s_mode = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_WORK_SEC)))         s_pomo_work_sec = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_REST_SEC)))         s_pomo_rest_sec = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TIME_WAKE)))        s_wake_m = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TIME_START)))       s_work_start_m = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TIME_LUNCH_START))) s_lunch_start_m = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TIME_LUNCH_END)))   s_lunch_end_m = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TIME_END)))         s_work_end_m = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TIME_SLEEP)))       s_sleep_m = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_ZODIAC)))           s_zodiac = t->value->int32;
  if (s_mode < MODE_TIME || s_mode > MODE_DAY) s_mode = MODE_TIME;
  if (s_zodiac != ZODIAC_TRADITIONAL) s_zodiac = ZODIAC_CLOCK;
  if (s_pomo_work_sec < 60) s_pomo_work_sec = 25 * 60;
  if (s_pomo_rest_sec < 60) s_pomo_rest_sec = 5 * 60;
  save_settings();

  // A new setting restarts the timer
  time_t now = time(NULL);
  if (s_mode == MODE_POMODORO) restart_pomodoro();
  evaluate_timer(localtime(&now), false);
  layer_mark_dirty(s_dial_layer);
}

static void load_kanji(void) {
  static const uint32_t ids[12] = {
    RESOURCE_ID_KANJI_00, RESOURCE_ID_KANJI_01, RESOURCE_ID_KANJI_02, RESOURCE_ID_KANJI_03,
    RESOURCE_ID_KANJI_04, RESOURCE_ID_KANJI_05, RESOURCE_ID_KANJI_06, RESOURCE_ID_KANJI_07,
    RESOURCE_ID_KANJI_08, RESOURCE_ID_KANJI_09, RESOURCE_ID_KANJI_10, RESOURCE_ID_KANJI_11,
  };
  for (int i = 0; i < 12; i++) {
    s_kanji[i] = gbitmap_create_with_resource(ids[i]);
    GColor *pal = s_kanji[i] ? gbitmap_get_palette(s_kanji[i]) : NULL;
    if (!pal) continue;
    // The SDK may reorder the palette, so recolour by colour, not by index.
    for (int j = 0; j < 4; j++) {
      GColor col = pal[j];
      s_kanji_pal_dim[i][j] = col;
      if (gcolor_equal(col, COL_TEAL)) {
        col = GColorWhite;
      } else if (gcolor_equal(col, COL_RING)) {
        col = GColorLightGray;
      }
      s_kanji_pal_lit[i][j] = col;
    }
  }
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_font_time  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_ORBITRON_42));
  s_font_date  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_ORBITRON_15));
  s_font_small = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_ORBITRON_11));
  s_font_tiny  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_ORBITRON_9));
  load_kanji();

  s_dial_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_dial_layer, dial_update_proc);
  layer_add_child(root, s_dial_layer);
}

static void window_unload(Window *window) {
  layer_destroy(s_dial_layer);
  fonts_unload_custom_font(s_font_time);
  fonts_unload_custom_font(s_font_date);
  fonts_unload_custom_font(s_font_small);
  fonts_unload_custom_font(s_font_tiny);
  for (int i = 0; i < 12; i++) {
    gbitmap_destroy(s_kanji[i]);
    s_kanji[i] = NULL;
  }
}

static void init(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);

  load_settings();
  time_t now = time(NULL);
  if (s_mode == MODE_POMODORO) restart_pomodoro();
  evaluate_timer(localtime(&now), false);
  app_message_register_inbox_received(inbox_received);
  app_message_open(256, 64);

  BatteryChargeState bs = battery_state_service_peek();
  s_battery = bs.charge_percent;
  s_charging = bs.is_charging;
  battery_state_service_subscribe(battery_handler);
  tick_timer_service_subscribe(SECOND_UNIT, tick_handler);
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
