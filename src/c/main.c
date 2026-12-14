#include <pebble.h>
#include <stdio.h>
#include <string.h>

// ============================================================================
// Docket — Pebble Time 2 (emery, 200x228, 64-color) Watchface
// Features:
//   - Digital time (12h/24h auto), Date, Battery + BT + Quiet Time moon
//   - Rich Open-Meteo Weather (temp, Hi/Lo, rain %, custom vector icons)
//   - Live Heart Rate (HealthMetricHeartRateBPM) & Daily Steps + Goal bar
//   - Next Calendar Appointment (.ics sync) with Quick View awareness
//   - Clay phone settings (4 themes, step goal, BT disconnect buzz, units, .ics)
// ============================================================================

#define SCREEN_W          200
#define SCREEN_H          228
#define PAD_X             10
#define DEFAULT_STEP_GOAL 10000
#define THEME_COUNT       4

// Weather icon codes sent from PebbleKit JS
typedef enum {
  WEATHER_ICON_UNKNOWN = 0,
  WEATHER_ICON_CLEAR   = 1,
  WEATHER_ICON_PARTLY  = 2,
  WEATHER_ICON_CLOUDY  = 3,
  WEATHER_ICON_RAIN    = 4,
  WEATHER_ICON_STORM   = 5,
  WEATHER_ICON_SNOW    = 6
} WeatherIconCode;

// Persistent storage keys
enum {
  PERSIST_KEY_WEATHER_TEMP = 1,
  PERSIST_KEY_WEATHER_COND = 2,
  PERSIST_KEY_WEATHER_ICON = 3,
  PERSIST_KEY_CAL_TIME     = 4,
  PERSIST_KEY_CAL_TITLE    = 5,
  PERSIST_KEY_COLOR_THEME  = 6,
  PERSIST_KEY_STEP_GOAL    = 7,
  PERSIST_KEY_BT_VIBE      = 8
};

// Pebble 64-color theme palette
typedef struct {
  GColor bg;
  GColor text_main;
  GColor text_muted;
  GColor divider;
  GColor weather;
  GColor hr;
  GColor steps;
  GColor steps_track;
  GColor card_bg;
  GColor card_title;
  GColor cal_accent;
  GColor cal_header_text;
  GColor bat_ok;
  GColor bat_warn;
  GColor bat_low;
  GColor cloud;
  GColor cloud_dark;
} ThemePalette;

static ThemePalette get_theme_palette(int index) {
  switch (index) {
    case 1: // Paper Daylight (Light — High Contrast)
      return (ThemePalette) {
        .bg              = GColorWhite,
        .text_main       = GColorBlack,
        .text_muted      = GColorBlack,
        .divider         = GColorDarkGray,
        .weather         = GColorDukeBlue,
        .hr              = GColorDarkCandyAppleRed,
        .steps           = GColorDarkGreen,
        .steps_track     = GColorLightGray,
        .card_bg         = GColorPastelYellow,
        .card_title      = GColorBlack,
        .cal_accent      = GColorDukeBlue,
        .cal_header_text = GColorWhite,
        .bat_ok          = GColorIslamicGreen,
        .bat_warn        = GColorWindsorTan,
        .bat_low         = GColorRed,
        .cloud           = GColorDarkGray,
        .cloud_dark      = GColorBlack
      };
    case 2: // Forest Tactile (Dark Green — High Contrast)
      return (ThemePalette) {
        .bg              = GColorBlack,
        .text_main       = GColorWhite,
        .text_muted      = GColorWhite,
        .divider         = GColorIslamicGreen,
        .weather         = GColorElectricBlue,
        .hr              = GColorSunsetOrange,
        .steps           = GColorBrightGreen,
        .steps_track     = GColorDarkGreen,
        .card_bg         = GColorDarkGreen,
        .card_title      = GColorWhite,
        .cal_accent      = GColorYellow,
        .cal_header_text = GColorBlack,
        .bat_ok          = GColorBrightGreen,
        .bat_warn        = GColorYellow,
        .bat_low         = GColorSunsetOrange,
        .cloud           = GColorWhite,
        .cloud_dark      = GColorLightGray
      };
    case 3: // Retro Amber (Dark Warm — High Contrast)
      return (ThemePalette) {
        .bg              = GColorBlack,
        .text_main       = GColorYellow,
        .text_muted      = GColorChromeYellow,
        .divider         = GColorOrange,
        .weather         = GColorWhite,
        .hr              = GColorSunsetOrange,
        .steps           = GColorSpringBud,
        .steps_track     = GColorBulgarianRose,
        .card_bg         = GColorBulgarianRose,
        .card_title      = GColorWhite,
        .cal_accent      = GColorYellow,
        .cal_header_text = GColorBlack,
        .bat_ok          = GColorSpringBud,
        .bat_warn        = GColorYellow,
        .bat_low         = GColorSunsetOrange,
        .cloud           = GColorWhite,
        .cloud_dark      = GColorChromeYellow
      };
    case 0: // Midnight Cobalt (Default — High Contrast E-Paper)
    default:
      return (ThemePalette) {
        .bg              = GColorBlack,
        .text_main       = GColorWhite,
        .text_muted      = GColorWhite,
        .divider         = GColorLightGray,
        .weather         = GColorElectricBlue,
        .hr              = GColorSunsetOrange,
        .steps           = GColorBrightGreen,
        .steps_track     = GColorDarkGray,
        .card_bg         = GColorOxfordBlue,
        .card_title      = GColorWhite,
        .cal_accent      = GColorYellow,
        .cal_header_text = GColorBlack,
        .bat_ok          = GColorBrightGreen,
        .bat_warn        = GColorYellow,
        .bat_low         = GColorSunsetOrange,
        .cloud           = GColorWhite,
        .cloud_dark      = GColorLightGray
      };
  }
}

// UI Layers
static Window *s_main_window;
static Layer *s_canvas_layer;
static TextLayer *s_date_layer;
static TextLayer *s_battery_layer;
static TextLayer *s_time_layer;
static TextLayer *s_temp_layer;
static TextLayer *s_cond_layer;
static TextLayer *s_steps_layer;
static TextLayer *s_steps_label_layer;
static TextLayer *s_hr_layer;
static TextLayer *s_cal_time_layer;
static TextLayer *s_cal_title_layer;

// State buffers
static char s_time_buf[8]        = "00:00";
static char s_date_buf[20]       = "FRI, DEC 11";
static char s_battery_buf[8]     = "100%";
static char s_temp_buf[12]       = "--°";
static char s_cond_buf[24]       = "--/--";
static char s_hr_buf[16]         = "-- BPM";
static char s_steps_buf[12]      = "0";
static char s_cal_time_buf[24]   = "CALENDAR";
static char s_cal_title_buf[48]  = "Syncing calendar...";

// Runtime state & user settings
static int s_theme_index         = 0;
static ThemePalette s_theme;
static int s_step_goal           = DEFAULT_STEP_GOAL;
static bool s_bt_vibe            = true;
static bool s_quiet_time         = false;

static int s_battery_pct         = 100;
static bool s_battery_charging   = false;
static bool s_bt_connected       = true;
static int s_weather_icon        = WEATHER_ICON_CLEAR;
static int s_steps_count         = 0;
static bool s_quick_view_active  = false;
static int s_minutes_since_sync  = 0;

// ----------------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------------
static void request_phone_refresh(void) {
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK && iter != NULL) {
    dict_write_uint8(iter, MESSAGE_KEY_RequestRefresh, 1);
    app_message_outbox_send();
  }
}

static void format_steps(int steps, char *buf, size_t size) {
  if (steps >= 1000) {
    snprintf(buf, size, "%d,%03d", steps / 1000, steps % 1000);
  } else {
    snprintf(buf, size, "%d", steps);
  }
}

static void apply_theme(void) {
  if (s_theme_index < 0 || s_theme_index >= THEME_COUNT) {
    s_theme_index = 0;
  }
  s_theme = get_theme_palette(s_theme_index);

  if (s_main_window) {
    window_set_background_color(s_main_window, s_theme.bg);
  }
  if (s_date_layer)      text_layer_set_text_color(s_date_layer, s_theme.text_muted);
  if (s_battery_layer)   text_layer_set_text_color(s_battery_layer, s_theme.text_muted);
  if (s_time_layer)      text_layer_set_text_color(s_time_layer, s_theme.text_main);
  if (s_temp_layer)        text_layer_set_text_color(s_temp_layer, s_theme.text_main);
  if (s_cond_layer)        text_layer_set_text_color(s_cond_layer, s_theme.weather);
  if (s_steps_layer)       text_layer_set_text_color(s_steps_layer, s_theme.text_main);
  if (s_steps_label_layer) text_layer_set_text_color(s_steps_label_layer, s_theme.steps);
  if (s_hr_layer)          text_layer_set_text_color(s_hr_layer, s_theme.text_main);
  if (s_cal_time_layer)    text_layer_set_text_color(s_cal_time_layer, s_theme.cal_header_text);
  if (s_cal_title_layer)   text_layer_set_text_color(s_cal_title_layer, s_theme.card_title);

  if (s_canvas_layer) {
    layer_mark_dirty(s_canvas_layer);
  }
}

// ----------------------------------------------------------------------------
// Canvas drawing: Status icons, Quiet Time moon, Weather, Heart, Steps & Card
// ----------------------------------------------------------------------------
static void draw_quiet_time_moon(GContext *ctx, int cx, int cy) {
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_circle(ctx, GPoint(cx, cy), 5);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_circle(ctx, GPoint(cx + 3, cy - 2), 4);
}

static void draw_battery_icon(GContext *ctx, int x, int y, int pct, bool charging) {
  graphics_context_set_stroke_color(ctx, s_theme.text_muted);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_rect(ctx, GRect(x, y, 22, 10));

  graphics_context_set_fill_color(ctx, s_theme.text_muted);
  graphics_fill_rect(ctx, GRect(x + 22, y + 3, 2, 4), 0, GCornerNone);

  GColor fill_color = s_theme.bat_ok;
  if (pct <= 20) {
    fill_color = s_theme.bat_low;
  } else if (pct <= 40) {
    fill_color = s_theme.bat_warn;
  }
  if (charging) {
    fill_color = s_theme.weather;
  }

  int fill_w = (pct * 18) / 100;
  if (fill_w < 2 && pct > 0) fill_w = 2;
  if (fill_w > 18) fill_w = 18;

  graphics_context_set_fill_color(ctx, fill_color);
  graphics_fill_rect(ctx, GRect(x + 2, y + 2, fill_w, 6), 0, GCornerNone);
}

static void draw_weather_icon(GContext *ctx, int cx, int cy, int icon_code) {
  switch (icon_code) {
    case WEATHER_ICON_CLEAR: {
      graphics_context_set_fill_color(ctx, s_theme.cal_accent);
      graphics_fill_circle(ctx, GPoint(cx, cy), 5);
      graphics_context_set_stroke_color(ctx, s_theme.cal_accent);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_line(ctx, GPoint(cx, cy - 10), GPoint(cx, cy - 7));
      graphics_draw_line(ctx, GPoint(cx, cy + 7),  GPoint(cx, cy + 10));
      graphics_draw_line(ctx, GPoint(cx - 10, cy), GPoint(cx - 7, cy));
      graphics_draw_line(ctx, GPoint(cx + 7, cy),  GPoint(cx + 10, cy));
      graphics_draw_line(ctx, GPoint(cx - 7, cy - 7), GPoint(cx - 5, cy - 5));
      graphics_draw_line(ctx, GPoint(cx + 5, cy + 5), GPoint(cx + 7, cy + 7));
      graphics_draw_line(ctx, GPoint(cx - 7, cy + 7), GPoint(cx - 5, cy + 5));
      graphics_draw_line(ctx, GPoint(cx + 5, cy - 5), GPoint(cx + 7, cy - 7));
      break;
    }
    case WEATHER_ICON_PARTLY: {
      graphics_context_set_fill_color(ctx, s_theme.cal_accent);
      graphics_fill_circle(ctx, GPoint(cx + 5, cy - 5), 4);
      graphics_context_set_fill_color(ctx, s_theme.cloud);
      graphics_fill_circle(ctx, GPoint(cx - 4, cy + 2), 4);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy), 5);
      graphics_fill_circle(ctx, GPoint(cx + 7, cy + 3), 4);
      graphics_fill_rect(ctx, GRect(cx - 5, cy + 2, 13, 4), 0, GCornerNone);
      break;
    }
    case WEATHER_ICON_RAIN:
    case WEATHER_ICON_STORM: {
      graphics_context_set_fill_color(ctx, s_theme.cloud_dark);
      graphics_fill_circle(ctx, GPoint(cx - 4, cy - 2), 4);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy - 4), 5);
      graphics_fill_circle(ctx, GPoint(cx + 7, cy - 1), 4);
      graphics_fill_rect(ctx, GRect(cx - 5, cy - 2, 13, 4), 0, GCornerNone);

      if (icon_code == WEATHER_ICON_STORM) {
        graphics_context_set_stroke_color(ctx, s_theme.cal_accent);
        graphics_context_set_stroke_width(ctx, 2);
        graphics_draw_line(ctx, GPoint(cx + 2, cy + 2), GPoint(cx - 2, cy + 7));
        graphics_draw_line(ctx, GPoint(cx - 2, cy + 7), GPoint(cx + 3, cy + 7));
        graphics_draw_line(ctx, GPoint(cx + 3, cy + 7), GPoint(cx - 1, cy + 12));
      } else {
        graphics_context_set_stroke_color(ctx, s_theme.weather);
        graphics_context_set_stroke_width(ctx, 2);
        graphics_draw_line(ctx, GPoint(cx - 4, cy + 5), GPoint(cx - 6, cy + 10));
        graphics_draw_line(ctx, GPoint(cx + 1, cy + 5), GPoint(cx - 1, cy + 10));
        graphics_draw_line(ctx, GPoint(cx + 6, cy + 5), GPoint(cx + 4, cy + 10));
      }
      break;
    }
    case WEATHER_ICON_SNOW: {
      graphics_context_set_fill_color(ctx, s_theme.cloud);
      graphics_fill_circle(ctx, GPoint(cx - 4, cy - 2), 4);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy - 4), 5);
      graphics_fill_circle(ctx, GPoint(cx + 7, cy - 1), 4);
      graphics_fill_rect(ctx, GRect(cx - 5, cy - 2, 13, 4), 0, GCornerNone);
      graphics_context_set_fill_color(ctx, s_theme.weather);
      graphics_fill_circle(ctx, GPoint(cx - 4, cy + 7), 1);
      graphics_fill_circle(ctx, GPoint(cx + 1, cy + 9), 1);
      graphics_fill_circle(ctx, GPoint(cx + 6, cy + 7), 1);
      break;
    }
    default: {
      graphics_context_set_fill_color(ctx, s_theme.cloud);
      graphics_fill_circle(ctx, GPoint(cx - 5, cy + 1), 4);
      graphics_fill_circle(ctx, GPoint(cx + 1, cy - 2), 5);
      graphics_fill_circle(ctx, GPoint(cx + 7, cy + 1), 4);
      graphics_fill_rect(ctx, GRect(cx - 5, cy + 1, 13, 4), 0, GCornerNone);
      break;
    }
  }
}

static void draw_heart_icon(GContext *ctx, int cx, int cy) {
  graphics_context_set_fill_color(ctx, s_theme.hr);
  graphics_fill_circle(ctx, GPoint(cx - 5, cy - 2), 5);
  graphics_fill_circle(ctx, GPoint(cx + 5, cy - 2), 5);
  GPoint tri_pts[3] = {
    GPoint(cx - 10, cy - 1),
    GPoint(cx + 10, cy - 1),
    GPoint(cx,      cy + 10)
  };
  GPathInfo tri_info = { .num_points = 3, .points = tri_pts };
  GPath *tri = gpath_create(&tri_info);
  gpath_draw_filled(ctx, tri);
  gpath_destroy(tri);
}

static void draw_steps_icon(GContext *ctx, int x, int y) {
  graphics_context_set_fill_color(ctx, s_theme.steps);
  graphics_fill_rect(ctx, GRect(x,     y,     4, 6), 2, GCornersAll);
  graphics_fill_rect(ctx, GRect(x,     y + 7, 4, 3), 1, GCornersAll);
  graphics_fill_rect(ctx, GRect(x + 6, y + 3, 4, 6), 2, GCornersAll);
  graphics_fill_rect(ctx, GRect(x + 6, y + 10, 4, 3), 1, GCornersAll);
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Background
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Top status bar: BT dot (left), optional Quiet Time moon (center-right), Battery (right)
  graphics_context_set_fill_color(ctx, s_bt_connected ? s_theme.weather : s_theme.bat_low);
  graphics_fill_circle(ctx, GPoint(PAD_X + 4, 12), 3);

  if (s_quiet_time) {
    draw_quiet_time_moon(ctx, 118, 12);
  }

  draw_battery_icon(ctx, SCREEN_W - PAD_X - 24, 7, s_battery_pct, s_battery_charging);

  // Horizontal dividers
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(PAD_X, 24),  GPoint(SCREEN_W - PAD_X, 24));
  graphics_draw_line(ctx, GPoint(PAD_X, 90),  GPoint(SCREEN_W - PAD_X, 90));
  graphics_draw_line(ctx, GPoint(PAD_X, 142), GPoint(SCREEN_W - PAD_X, 142));

  // Vertical divider between Weather (left) and Steps (right)
  graphics_draw_line(ctx, GPoint(104, 95), GPoint(104, 138));

  // Weather icon (left column), Steps footprint icon (right column), Heart icon (HR strip)
  draw_weather_icon(ctx, 22, 108, s_weather_icon);
  draw_steps_icon(ctx, 111, 124);
  draw_heart_icon(ctx, 22, 157);

  // Bottom Calendar Appointment Card (hidden when Timeline Quick View is active)
  if (!s_quick_view_active) {
    // Card body
    GRect card_rect = GRect(PAD_X, 173, SCREEN_W - (PAD_X * 2), 51);
    graphics_context_set_fill_color(ctx, s_theme.card_bg);
    graphics_fill_rect(ctx, card_rect, 4, GCornersAll);

    // High-contrast top header banner for event time / countdown
    GRect header_rect = GRect(PAD_X, 173, SCREEN_W - (PAD_X * 2), 21);
    graphics_context_set_fill_color(ctx, s_theme.cal_accent);
    graphics_fill_rect(ctx, header_rect, 4, GCornersTop);
  }
}

// ----------------------------------------------------------------------------
// Data update handlers
// ----------------------------------------------------------------------------
static void update_time(struct tm *tick_time) {
  if (clock_is_24h_style()) {
    strftime(s_time_buf, sizeof(s_time_buf), "%H:%M", tick_time);
  } else {
    strftime(s_time_buf, sizeof(s_time_buf), "%I:%M", tick_time);
    if (s_time_buf[0] == '0') {
      memmove(s_time_buf, s_time_buf + 1, strlen(s_time_buf));
    }
  }

  strftime(s_date_buf, sizeof(s_date_buf), "%a, %b %d", tick_time);
  for (size_t i = 0; s_date_buf[i] != '\0'; i++) {
    if (s_date_buf[i] >= 'a' && s_date_buf[i] <= 'z') {
      s_date_buf[i] = (char)(s_date_buf[i] - 'a' + 'A');
    }
  }

  text_layer_set_text(s_time_layer, s_time_buf);
  text_layer_set_text(s_date_layer, s_date_buf);

  bool qt = quiet_time_is_active();
  if (qt != s_quiet_time) {
    s_quiet_time = qt;
    layer_mark_dirty(s_canvas_layer);
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time(tick_time);

  // Refresh weather & calendar every 30 minutes
  s_minutes_since_sync++;
  if (s_minutes_since_sync >= 30) {
    s_minutes_since_sync = 0;
    request_phone_refresh();
  }
}

static void battery_handler(BatteryChargeState state) {
  s_battery_pct = state.charge_percent;
  s_battery_charging = state.is_charging;
  snprintf(s_battery_buf, sizeof(s_battery_buf), "%d%%", s_battery_pct);
  text_layer_set_text(s_battery_layer, s_battery_buf);
  layer_mark_dirty(s_canvas_layer);
}

static void bt_handler(bool connected) {
  s_bt_connected = connected;
  s_quiet_time = quiet_time_is_active();
  if (!connected && s_bt_vibe && !s_quiet_time) {
    vibes_double_pulse();
  }
  layer_mark_dirty(s_canvas_layer);
}

static void update_heart_rate(void) {
#ifdef PBL_HEALTH
  time_t now = time(NULL);
  HealthServiceAccessibilityMask mask =
      health_service_metric_aggregate_averaged_accessible(
          HealthMetricHeartRateBPM, now, now,
          HealthAggregationAvg, HealthServiceTimeScopeOnce);
  if (mask & HealthServiceAccessibilityMaskAvailable) {
    HealthValue bpm = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (bpm <= 0) {
      bpm = health_service_peek_current_value(HealthMetricHeartRateRawBPM);
    }
    if (bpm > 0) {
      snprintf(s_hr_buf, sizeof(s_hr_buf), "%d BPM", (int)bpm);
      text_layer_set_text(s_hr_layer, s_hr_buf);
      return;
    }
  }
#endif
  snprintf(s_hr_buf, sizeof(s_hr_buf), "-- BPM");
  text_layer_set_text(s_hr_layer, s_hr_buf);
}

static void update_steps(void) {
#ifdef PBL_HEALTH
  HealthServiceAccessibilityMask mask = health_service_metric_accessible(
      HealthMetricStepCount, time_start_of_today(), time(NULL));
  if (mask & HealthServiceAccessibilityMaskAvailable) {
    s_steps_count = (int)health_service_sum_today(HealthMetricStepCount);
    format_steps(s_steps_count, s_steps_buf, sizeof(s_steps_buf));
    text_layer_set_text(s_steps_layer, s_steps_buf);
    layer_mark_dirty(s_canvas_layer);
    return;
  }
#endif
  s_steps_count = 0;
  snprintf(s_steps_buf, sizeof(s_steps_buf), "--");
  text_layer_set_text(s_steps_layer, s_steps_buf);
  layer_mark_dirty(s_canvas_layer);
}

#ifdef PBL_HEALTH
static void health_handler(HealthEventType event, void *context) {
  if (event == HealthEventHeartRateUpdate || event == HealthEventSignificantUpdate) {
    update_heart_rate();
  }
  if (event == HealthEventMovementUpdate || event == HealthEventSignificantUpdate) {
    update_steps();
  }
}
#endif

static void unobstructed_change_handler(AnimationProgress progress, void *context) {
  Layer *root = window_get_root_layer(s_main_window);
  GRect full = layer_get_bounds(root);
  GRect unobstructed = layer_get_unobstructed_bounds(root);

  s_quick_view_active = (unobstructed.size.h < full.size.h);
  layer_set_hidden(text_layer_get_layer(s_cal_time_layer), s_quick_view_active);
  layer_set_hidden(text_layer_get_layer(s_cal_title_layer), s_quick_view_active);
  layer_mark_dirty(s_canvas_layer);
}

// ----------------------------------------------------------------------------
// AppMessage handlers (Weather, Calendar, & Clay Settings)
// ----------------------------------------------------------------------------
static void inbox_received_callback(DictionaryIterator *iter, void *context) {
  // Weather
  Tuple *temp_t = dict_find(iter, MESSAGE_KEY_WeatherTemp);
  if (temp_t) {
    snprintf(s_temp_buf, sizeof(s_temp_buf), "%d°", (int)temp_t->value->int32);
    text_layer_set_text(s_temp_layer, s_temp_buf);
    persist_write_int(PERSIST_KEY_WEATHER_TEMP, (int)temp_t->value->int32);
  }

  Tuple *cond_t = dict_find(iter, MESSAGE_KEY_WeatherCondition);
  if (cond_t && cond_t->type == TUPLE_CSTRING) {
    snprintf(s_cond_buf, sizeof(s_cond_buf), "%s", cond_t->value->cstring);
    text_layer_set_text(s_cond_layer, s_cond_buf);
    persist_write_string(PERSIST_KEY_WEATHER_COND, s_cond_buf);
  }

  Tuple *icon_t = dict_find(iter, MESSAGE_KEY_WeatherIcon);
  if (icon_t) {
    s_weather_icon = (int)icon_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_ICON, s_weather_icon);
  }

  // Next Calendar Appointment
  Tuple *cal_time_t = dict_find(iter, MESSAGE_KEY_CalendarTime);
  if (cal_time_t && cal_time_t->type == TUPLE_CSTRING) {
    snprintf(s_cal_time_buf, sizeof(s_cal_time_buf), "%s", cal_time_t->value->cstring);
    text_layer_set_text(s_cal_time_layer, s_cal_time_buf);
    persist_write_string(PERSIST_KEY_CAL_TIME, s_cal_time_buf);
  }

  Tuple *cal_title_t = dict_find(iter, MESSAGE_KEY_CalendarTitle);
  if (cal_title_t && cal_title_t->type == TUPLE_CSTRING) {
    snprintf(s_cal_title_buf, sizeof(s_cal_title_buf), "%s", cal_title_t->value->cstring);
    text_layer_set_text(s_cal_title_layer, s_cal_title_buf);
    persist_write_string(PERSIST_KEY_CAL_TITLE, s_cal_title_buf);
  }

  // Clay Settings
  Tuple *theme_t = dict_find(iter, MESSAGE_KEY_ColorTheme);
  if (theme_t) {
    s_theme_index = (int)theme_t->value->int32;
    persist_write_int(PERSIST_KEY_COLOR_THEME, s_theme_index);
    apply_theme();
  }

  Tuple *goal_t = dict_find(iter, MESSAGE_KEY_StepGoal);
  if (goal_t) {
    int new_goal = (int)goal_t->value->int32;
    if (new_goal >= 1000 && new_goal <= 100000) {
      s_step_goal = new_goal;
      persist_write_int(PERSIST_KEY_STEP_GOAL, s_step_goal);
    }
  }

  Tuple *vibe_t = dict_find(iter, MESSAGE_KEY_BtVibe);
  if (vibe_t) {
    s_bt_vibe = (vibe_t->value->int32 != 0);
    persist_write_bool(PERSIST_KEY_BT_VIBE, s_bt_vibe);
  }

  layer_mark_dirty(s_canvas_layer);
}

static void load_cached_data(void) {
  if (persist_exists(PERSIST_KEY_COLOR_THEME)) {
    s_theme_index = (int)persist_read_int(PERSIST_KEY_COLOR_THEME);
  }
  if (persist_exists(PERSIST_KEY_STEP_GOAL)) {
    int saved_goal = (int)persist_read_int(PERSIST_KEY_STEP_GOAL);
    if (saved_goal >= 1000 && saved_goal <= 100000) {
      s_step_goal = saved_goal;
    }
  }
  if (persist_exists(PERSIST_KEY_BT_VIBE)) {
    s_bt_vibe = persist_read_bool(PERSIST_KEY_BT_VIBE);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_TEMP)) {
    int cached_temp = (int)persist_read_int(PERSIST_KEY_WEATHER_TEMP);
    snprintf(s_temp_buf, sizeof(s_temp_buf), "%d°", cached_temp);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_COND)) {
    persist_read_string(PERSIST_KEY_WEATHER_COND, s_cond_buf, sizeof(s_cond_buf));
  }
  if (persist_exists(PERSIST_KEY_WEATHER_ICON)) {
    s_weather_icon = (int)persist_read_int(PERSIST_KEY_WEATHER_ICON);
  }
  if (persist_exists(PERSIST_KEY_CAL_TIME)) {
    persist_read_string(PERSIST_KEY_CAL_TIME, s_cal_time_buf, sizeof(s_cal_time_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL_TITLE)) {
    persist_read_string(PERSIST_KEY_CAL_TITLE, s_cal_title_buf, sizeof(s_cal_title_buf));
  }

  s_theme = get_theme_palette(s_theme_index);
}

static TextLayer *make_text_layer(GRect frame, const char *font_key, GColor color,
                                  GTextAlignment align, const char *initial_text) {
  TextLayer *tl = text_layer_create(frame);
  text_layer_set_background_color(tl, GColorClear);
  text_layer_set_text_color(tl, color);
  text_layer_set_font(tl, fonts_get_system_font(font_key));
  text_layer_set_text_alignment(tl, align);
  text_layer_set_overflow_mode(tl, GTextOverflowModeTrailingEllipsis);
  text_layer_set_text(tl, initial_text);
  return tl;
}

// ----------------------------------------------------------------------------
// Window lifecycle
// ----------------------------------------------------------------------------
static void main_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  load_cached_data();
  window_set_background_color(window, s_theme.bg);

  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(root, s_canvas_layer);

  // Top Bar: Date (left) & Battery % (right) — matched 18px bold
  s_date_layer = make_text_layer(
      GRect(PAD_X + 12, 1, 96, 20),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.text_muted, GTextAlignmentLeft, s_date_buf);
  s_battery_layer = make_text_layer(
      GRect(SCREEN_W - PAD_X - 76, 1, 48, 20),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.text_muted, GTextAlignmentRight, s_battery_buf);

  // Hero Digital Time (60px Emery LECO Bold)
  s_time_layer = make_text_layer(
      GRect(0, 20, SCREEN_W, 66),
      FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM, s_theme.text_main, GTextAlignmentCenter, s_time_buf);

  // Left Data Column: Weather Temp + High-Contrast Bold Subline (Hi/Lo + Rain %)
  s_temp_layer = make_text_layer(
      GRect(40, 92, 62, 28),
      FONT_KEY_GOTHIC_24_BOLD, s_theme.text_main, GTextAlignmentLeft, s_temp_buf);
  s_cond_layer = make_text_layer(
      GRect(PAD_X, 118, 92, 22),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.weather, GTextAlignmentLeft, s_cond_buf);

  // Right Data Column: Daily Steps (prominent, no progress bar)
  s_steps_layer = make_text_layer(
      GRect(110, 92, 84, 28),
      FONT_KEY_GOTHIC_24_BOLD, s_theme.text_main, GTextAlignmentLeft, s_steps_buf);
  s_steps_label_layer = make_text_layer(
      GRect(126, 118, 66, 22),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.steps, GTextAlignmentLeft, "STEPS");

  // Middle Strip: Live Heart Rate (larger 24px bold beside heart icon)
  s_hr_layer = make_text_layer(
      GRect(38, 141, 152, 28),
      FONT_KEY_GOTHIC_24_BOLD, s_theme.text_main, GTextAlignmentLeft, s_hr_buf);

  // Bottom Card: High-contrast header banner + appointment title
  s_cal_time_layer = make_text_layer(
      GRect(PAD_X + 6, 171, SCREEN_W - (PAD_X * 2) - 12, 22),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.cal_header_text, GTextAlignmentLeft, s_cal_time_buf);
  s_cal_title_layer = make_text_layer(
      GRect(PAD_X + 6, 195, SCREEN_W - (PAD_X * 2) - 12, 26),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.card_title, GTextAlignmentLeft, s_cal_title_buf);

  layer_add_child(root, text_layer_get_layer(s_date_layer));
  layer_add_child(root, text_layer_get_layer(s_battery_layer));
  layer_add_child(root, text_layer_get_layer(s_time_layer));
  layer_add_child(root, text_layer_get_layer(s_temp_layer));
  layer_add_child(root, text_layer_get_layer(s_cond_layer));
  layer_add_child(root, text_layer_get_layer(s_steps_layer));
  layer_add_child(root, text_layer_get_layer(s_steps_label_layer));
  layer_add_child(root, text_layer_get_layer(s_hr_layer));
  layer_add_child(root, text_layer_get_layer(s_cal_time_layer));
  layer_add_child(root, text_layer_get_layer(s_cal_title_layer));

  // Populate initial live state
  s_quiet_time = quiet_time_is_active();
  time_t now = time(NULL);
  update_time(localtime(&now));
  battery_handler(battery_state_service_peek());
  s_bt_connected = connection_service_peek_pebble_app_connection();
  update_heart_rate();
  update_steps();
  unobstructed_change_handler(0, NULL);
}

static void main_window_unload(Window *window) {
  text_layer_destroy(s_date_layer);
  text_layer_destroy(s_battery_layer);
  text_layer_destroy(s_time_layer);
  text_layer_destroy(s_temp_layer);
  text_layer_destroy(s_cond_layer);
  text_layer_destroy(s_steps_layer);
  text_layer_destroy(s_steps_label_layer);
  text_layer_destroy(s_hr_layer);
  text_layer_destroy(s_cal_time_layer);
  text_layer_destroy(s_cal_title_layer);
  layer_destroy(s_canvas_layer);
}

static void init(void) {
  s_theme = get_theme_palette(0);
  s_main_window = window_create();
  window_set_background_color(s_main_window, s_theme.bg);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload
  });
  window_stack_push(s_main_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  battery_state_service_subscribe(battery_handler);
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = bt_handler
  });

#ifdef PBL_HEALTH
  health_service_events_subscribe(health_handler, NULL);
#endif

  UnobstructedAreaHandlers unobstructed_handlers = {
    .change = unobstructed_change_handler
  };
  unobstructed_area_service_subscribe(unobstructed_handlers, NULL);

  app_message_register_inbox_received(inbox_received_callback);
  app_message_open(512, 64);
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
#ifdef PBL_HEALTH
  health_service_events_unsubscribe();
#endif
  unobstructed_area_service_unsubscribe();
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
