#include <pebble.h>

// ---------------------------------------------------------------------------
// Cyberpunk Zodiac - Pebble Round 2 (gabbro, 260x260)
//
//   outer ring : 60 ticks = the minutes of the current hour. The ticks that have
//                passed light up in cyan, like a timer filling up; the current
//                minute blinks in magenta once a second
//   inner ring : 12 arcs with the 12 zodiac hours (子 = 23:00-01:00, 丑 = 01:00-03:00 ...).
//                The current one is a thick magenta arc with a white character
//   centre     : battery, time, date, tagline
// ---------------------------------------------------------------------------

#define TAGLINE "MIDNIGHT COURIER 2078"

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_font_time, s_font_date, s_font_small, s_font_tiny, s_font_kanji;
static int s_battery = 100;
static bool s_charging = false;
static bool s_blink = false;

static const char *const ZODIAC[12] = {
  "子", "丑", "寅", "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥"
};
static const char *const WEEKDAY[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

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
  const int cur_branch = ((t->tm_hour + 1) / 2) % 12;   // 23-01 = 0 (子), 01-03 = 1 (丑) ...

  const GColor DIM = GColorMidnightGreen;
  const GColor TEAL = GColorTiffanyBlue;
  const GColor PINK = GColorShockingPink;

  // 1) outer ring: frame + 60 minute ticks
  graphics_context_set_stroke_color(ctx, DIM);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_circle(ctx, c, radius - 3);
  for (int m = 0; m < 60; m++) {
    int32_t ang = TRIG_MAX_ANGLE * m / 60;
    bool major = (m % 5 == 0);
    int r_out = radius - 8;
    int r_in = r_out - (major ? 14 : 7);
    if (m == cur_min) {
      graphics_context_set_stroke_color(ctx, s_blink ? GColorWhite : PINK);
      graphics_context_set_stroke_width(ctx, 3);
      graphics_draw_line(ctx, polar(c, ang, r_in - 2), polar(c, ang, r_out + 2));
      continue;
    }
    bool lit = m < cur_min;
    graphics_context_set_stroke_width(ctx, (major || lit) ? 2 : 1);
    graphics_context_set_stroke_color(ctx, lit ? GColorCyan : DIM);
    graphics_draw_line(ctx, polar(c, ang, r_in), polar(c, ang, r_out));
  }

  // 2) inner ring: 12 arcs, one per zodiac hour, centred on the characters
  GRect inner = grect_crop(b, radius - 103);
  for (int i = 0; i < 12; i++) {
    int32_t mid = TRIG_MAX_ANGLE * i / 12;
    int32_t half = DEG_TO_TRIGANGLE(i == cur_branch ? 15 : 11);
    graphics_context_set_stroke_width(ctx, i == cur_branch ? 5 : 2);
    graphics_context_set_stroke_color(ctx, i == cur_branch ? PINK : DIM);
    graphics_draw_arc(ctx, inner, GOvalScaleModeFitCircle, mid - half, mid + half);
  }

  // 3) the 12 characters
  for (int i = 0; i < 12; i++) {
    GPoint p = polar(c, TRIG_MAX_ANGLE * i / 12, 88);
    graphics_context_set_text_color(ctx, i == cur_branch ? GColorWhite : TEAL);
    graphics_draw_text(ctx, ZODIAC[i], s_font_kanji, GRect(p.x - 18, p.y - 21, 36, 34),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  }

  // 4) battery
  char buf[24];
  if (s_charging) {
    snprintf(buf, sizeof(buf), "CHG %d%%", s_battery);
  } else {
    snprintf(buf, sizeof(buf), "BAT %d%%", s_battery);
  }
  graphics_context_set_text_color(ctx, GColorLightGray);
  graphics_draw_text(ctx, buf, s_font_small, GRect(c.x - 45, 46, 90, 18),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  GRect bar = GRect(c.x - 30, 68, 60, 6);
  graphics_context_set_stroke_color(ctx, GColorDarkGray);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_rect(ctx, bar);
  graphics_context_set_fill_color(ctx, s_battery <= 20 ? GColorChromeYellow : GColorCyan);
  graphics_fill_rect(ctx, GRect(bar.origin.x + 1, bar.origin.y + 1,
                                (bar.size.w - 2) * s_battery / 100, bar.size.h - 2),
                     0, GCornerNone);

  // 5) time, magenta line, date, tagline
  strftime(buf, sizeof(buf), clock_is_24h_style() ? "%H:%M" : "%I:%M", t);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, buf, s_font_time, GRect(0, 78, b.size.w, 56),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  graphics_context_set_stroke_color(ctx, PINK);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_line(ctx, GPoint(c.x - 52, 140), GPoint(c.x + 52, 140));

  snprintf(buf, sizeof(buf), "%s %d.%02d", WEEKDAY[t->tm_wday], t->tm_mon + 1, t->tm_mday);
  graphics_context_set_text_color(ctx, GColorCyan);
  graphics_draw_text(ctx, buf, s_font_date, GRect(0, 143, b.size.w, 28),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  graphics_context_set_text_color(ctx, GColorChromeYellow);
  graphics_draw_text(ctx, TAGLINE, s_font_tiny, GRect(0, 177, b.size.w, 16),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_blink = !s_blink;
  layer_mark_dirty(s_dial_layer);
}

static void battery_handler(BatteryChargeState state) {
  s_battery = state.charge_percent;
  s_charging = state.is_charging;
  layer_mark_dirty(s_dial_layer);
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_font_time  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_ORBITRON_46));
  s_font_date  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_ORBITRON_22));
  s_font_small = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_SAIRA_14));
  s_font_tiny  = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_SAIRA_12));
  s_font_kanji = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_KANJI_26));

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
  fonts_unload_custom_font(s_font_kanji);
}

static void init(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);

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
