#include <pebble.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ============================================================================
// Docket — Pebble Time 2 (emery, 200x228, 64-color) Watchface
// Features:
//   - Bold 60px LECO clock, matched 18px date & battery, Quiet Time moon
//   - High-contrast Open-Meteo weather (temp, Hi/Lo, rain %, custom icons)
//   - 4 fully configurable stat slots (Steps, HR, Phone Battery, Sunrise/Sunset,
//     Feels-Like, Rain %, Wind, Sleep, Distance, Active Mins, Calories, or Off)
//   - High-contrast Next Calendar Appointment card (Phone Calendar plugin)
//   - Tap-to-expand overlays (Weather Forecast, Steps + HR Graphs, 3-Event Agenda)
//     with haptic micro-tick and 10s auto-return
//   - Clay settings with 4 high-contrast 64-color themes
// ============================================================================

#define SCREEN_W           200
#define SCREEN_H           228
#define PAD_X              5
#define THEME_COUNT        4
#define SLOT_COUNT         4
#define HOURLY_SLOTS       4
#define GRAPH_BUCKETS      12
#define OVERLAY_TIMEOUT_MS 10000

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

// Configurable slot metric types (matches src/pkjs/config.js)
typedef enum {
  SLOT_OFF       = 0,
  SLOT_STEPS     = 1,
  SLOT_HR        = 2,
  SLOT_PHONE_BAT = 3,
  SLOT_SUN       = 4,
  SLOT_FEELS     = 5,
  SLOT_PRECIP    = 6,
  SLOT_WIND      = 7,
  SLOT_SLEEP     = 8,
  SLOT_DISTANCE  = 9,
  SLOT_ACTIVE    = 10,
  SLOT_CALORIES  = 11
} SlotType;

// Tap-to-expand full-screen overlays
typedef enum {
  OVERLAY_NONE    = 0,
  OVERLAY_WEATHER = 1,
  OVERLAY_HEALTH  = 2,
  OVERLAY_AGENDA  = 3
} OverlayType;

typedef struct {
  char label[8];
  int temp;
  int rain;
  int icon;
} HourlyPoint;

// Persistent storage keys
enum {
  PERSIST_KEY_WEATHER_TEMP   = 1,
  PERSIST_KEY_WEATHER_COND   = 2,
  PERSIST_KEY_WEATHER_ICON   = 3,
  PERSIST_KEY_CAL_TIME       = 4,
  PERSIST_KEY_CAL_TITLE      = 5,
  PERSIST_KEY_COLOR_THEME    = 6,
  PERSIST_KEY_BT_VIBE        = 8,
  PERSIST_KEY_SLOT_1         = 9,
  PERSIST_KEY_SLOT_2         = 10,
  PERSIST_KEY_SLOT_3         = 11,
  PERSIST_KEY_SLOT_4         = 12,
  PERSIST_KEY_PHONE_BAT      = 13,
  PERSIST_KEY_SUN_TIME       = 14,
  PERSIST_KEY_SUN_IS_RISE    = 15,
  PERSIST_KEY_WEATHER_FEELS  = 16,
  PERSIST_KEY_WEATHER_WIND   = 17,
  PERSIST_KEY_WEATHER_RAIN   = 18,
  PERSIST_KEY_USE_METRIC     = 19,
  PERSIST_KEY_TOUCH_ENABLED  = 20,
  PERSIST_KEY_WEATHER_HOURLY = 21,
  PERSIST_KEY_SUN_RISE_STR   = 22,
  PERSIST_KEY_SUN_SET_STR    = 23,
  PERSIST_KEY_CAL_RANGE      = 24,
  PERSIST_KEY_CAL_LOC        = 25,
  PERSIST_KEY_CAL2_TIME      = 26,
  PERSIST_KEY_CAL2_TITLE     = 27,
  PERSIST_KEY_CAL3_TIME      = 28,
  PERSIST_KEY_CAL3_TITLE     = 29
};

// Pebble 64-color high-contrast theme palette
typedef struct {
  GColor bg;
  GColor text_main;
  GColor text_muted;
  GColor divider;
  GColor weather;
  GColor sun;
  GColor hr;
  GColor steps;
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
        .sun             = GColorOrange,
        .hr              = GColorDarkCandyAppleRed,
        .steps           = GColorDarkGreen,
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
        .sun             = GColorYellow,
        .hr              = GColorSunsetOrange,
        .steps           = GColorBrightGreen,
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
        .sun             = GColorYellow,
        .hr              = GColorSunsetOrange,
        .steps           = GColorSpringBud,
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
        .sun             = GColorYellow,
        .hr              = GColorSunsetOrange,
        .steps           = GColorBrightGreen,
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
static Layer *s_overlay_layer;
static TextLayer *s_date_layer;
static TextLayer *s_battery_layer;
static TextLayer *s_time_layer;
static TextLayer *s_temp_layer;
static TextLayer *s_cond_layer;
static TextLayer *s_slot_layers[SLOT_COUNT];
static TextLayer *s_cal_time_layer;
static TextLayer *s_cal_title_layer;

// State text buffers
static char s_time_buf[8]             = "00:00";
static char s_date_buf[20]            = "FRI, DEC 11";
static char s_battery_buf[8]          = "100%";
static char s_temp_buf[12]            = "--°";
static char s_cond_buf[24]            = "--/--";
static char s_slot_bufs[SLOT_COUNT][16];
static char s_sun_time_buf[12]        = "--:--";
static char s_sun_rise_buf[12]        = "--:--";
static char s_sun_set_buf[12]         = "--:--";
static char s_hourly_raw[80]          = "";

static char s_cal_time_buf[24]        = "CALENDAR";
static char s_cal_title_buf[48]       = "Syncing calendar...";
static char s_cal_range_buf[24]       = "";
static char s_cal_loc_buf[36]         = "";
static char s_cal2_time_buf[24]       = "";
static char s_cal2_title_buf[36]      = "";
static char s_cal3_time_buf[24]       = "";
static char s_cal3_title_buf[36]      = "";

// Parsed hourly forecast
static HourlyPoint s_hourly[HOURLY_SLOTS];
static int s_hourly_count             = 0;

// On-demand Health graph buckets (populated when Health overlay opens)
static uint16_t s_steps_bars[GRAPH_BUCKETS];
static uint16_t s_steps_bar_max       = 0;
static uint8_t s_hr_points[GRAPH_BUCKETS];
static uint8_t s_hr_min               = 0;
static uint8_t s_hr_max               = 0;
static bool s_has_hr_history          = false;

// User settings & live metric values
static int s_theme_index              = 0;
static ThemePalette s_theme;
static int s_slots[SLOT_COUNT]        = { SLOT_STEPS, SLOT_HR, SLOT_PHONE_BAT, SLOT_SUN };
static bool s_bt_vibe                 = true;
static bool s_touch_enabled           = true;
static bool s_use_metric              = false;
static bool s_quiet_time              = false;

static int s_battery_pct              = 100;
static bool s_battery_charging        = false;
static bool s_bt_connected            = true;
static int s_weather_icon             = WEATHER_ICON_CLEAR;
static int s_weather_feels            = 999;
static int s_weather_wind             = -1;
static int s_weather_precip           = -1;
static int s_phone_battery            = -1;
static bool s_sun_is_rise             = true;

static int s_steps_count              = -1;
static int s_hr_bpm                   = -1;
static int s_sleep_minutes            = -1;
static int s_distance_meters          = -1;
static int s_active_minutes           = -1;
static int s_calories_total           = -1;

static bool s_quick_view_active       = false;
static int s_minutes_since_sync       = 0;

// Overlay & touch interaction state
static OverlayType s_active_overlay   = OVERLAY_NONE;
static AppTimer *s_overlay_timer      = NULL;
static bool s_touch_subscribed        = false;
static bool s_touch_down              = false;
static int16_t s_touch_start_x        = 0;
static int16_t s_touch_start_y        = 0;

// Forward declarations
static void close_overlay(bool haptic);
static void open_overlay(OverlayType type, bool haptic);

// ----------------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------------
static void trigger_micro_tick(uint32_t ms) {
  if (quiet_time_is_active()) return;
  uint32_t segments[1] = { ms };
  VibePattern pat = {
    .durations = segments,
    .num_segments = 1
  };
  vibes_enqueue_custom_pattern(pat);
}

static void request_phone_refresh(void) {
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK && iter != NULL) {
    dict_write_uint8(iter, MESSAGE_KEY_RequestRefresh, 1);
    app_message_outbox_send();
  }
}

static void format_comma_int(int val, char *buf, size_t size) {
  if (val >= 1000) {
    snprintf(buf, size, "%d,%03d", val / 1000, val % 1000);
  } else {
    snprintf(buf, size, "%d", val);
  }
}

static const char *weather_icon_name(int icon_code) {
  switch (icon_code) {
    case WEATHER_ICON_CLEAR:  return "Clear";
    case WEATHER_ICON_PARTLY: return "Partly Cl.";
    case WEATHER_ICON_CLOUDY: return "Cloudy";
    case WEATHER_ICON_RAIN:   return "Rain";
    case WEATHER_ICON_STORM:  return "Storm";
    case WEATHER_ICON_SNOW:   return "Snow";
    default:                  return "Weather";
  }
}

// Parse "10P,49,10,1|1A,46,20,2|..." into s_hourly[]
static void parse_hourly_forecast(const char *packed) {
  s_hourly_count = 0;
  if (!packed || packed[0] == '\0') return;

  const char *p = packed;
  while (*p && s_hourly_count < HOURLY_SLOTS) {
    HourlyPoint *pt = &s_hourly[s_hourly_count];
    pt->label[0] = '\0';
    pt->temp = 0;
    pt->rain = 0;
    pt->icon = WEATHER_ICON_CLEAR;

    // Field 0: label
    size_t li = 0;
    while (*p && *p != ',' && *p != '|') {
      if (li + 1 < sizeof(pt->label)) pt->label[li++] = *p;
      p++;
    }
    pt->label[li] = '\0';
    if (*p == ',') p++;

    // Field 1: temp
    pt->temp = atoi(p);
    while (*p && *p != ',' && *p != '|') p++;
    if (*p == ',') p++;

    // Field 2: rain %
    pt->rain = atoi(p);
    while (*p && *p != ',' && *p != '|') p++;
    if (*p == ',') p++;

    // Field 3: icon
    pt->icon = atoi(p);
    while (*p && *p != '|') p++;
    if (*p == '|') p++;

    if (pt->label[0] != '\0') {
      s_hourly_count++;
    }
  }
}

// Load on-watch minute history into 12 hourly steps bars + 12 half-hour HR points
static void load_health_graphs(void) {
  memset(s_steps_bars, 0, sizeof(s_steps_bars));
  memset(s_hr_points, 0, sizeof(s_hr_points));
  s_steps_bar_max = 0;
  s_hr_min = 255;
  s_hr_max = 0;
  s_has_hr_history = false;

#ifdef PBL_HEALTH
  const uint32_t chunk_mins = 60;
  HealthMinuteData *buf = malloc(chunk_mins * sizeof(HealthMinuteData));
  if (!buf) return;

  time_t now = time(NULL);
  time_t hour_end = now;

  // 12 hourly chunks going backward from now
  for (int h = GRAPH_BUCKETS - 1; h >= 0; h--) {
    time_t t_end = hour_end - (time_t)((GRAPH_BUCKETS - 1 - h) * 3600);
    time_t t_start = t_end - 3600;
    uint32_t count = health_service_get_minute_history(buf, chunk_mins, &t_start, &t_end);

    uint32_t hour_steps = 0;
    // Also populate the 12 half-hour HR buckets from the most recent 6 hours (h = 6..11)
    uint32_t hr_sum[2] = { 0, 0 };
    uint32_t hr_cnt[2] = { 0, 0 };

    for (uint32_t i = 0; i < count; i++) {
      if (buf[i].is_invalid) continue;
      hour_steps += buf[i].steps;

      if (h >= 6 && buf[i].heart_rate_bpm > 0) {
        int half = (i < (count / 2)) ? 0 : 1;
        hr_sum[half] += buf[i].heart_rate_bpm;
        hr_cnt[half]++;
      }
    }

    if (hour_steps == 0) {
      time_t sum_end = hour_end - (time_t)((GRAPH_BUCKETS - 1 - h) * 3600);
      time_t sum_start = sum_end - 3600;
      if (health_service_metric_accessible(HealthMetricStepCount, sum_start, sum_end) &
          HealthServiceAccessibilityMaskAvailable) {
        HealthValue s = health_service_sum(HealthMetricStepCount, sum_start, sum_end);
        if (s > 0) hour_steps = (uint32_t)s;
      }
    }

    if (hour_steps > 65535) hour_steps = 65535;
    s_steps_bars[h] = (uint16_t)hour_steps;
    if (s_steps_bars[h] > s_steps_bar_max) {
      s_steps_bar_max = s_steps_bars[h];
    }

    if (h >= 6) {
      int base_idx = (h - 6) * 2;
      for (int half = 0; half < 2; half++) {
        if (hr_cnt[half] > 0) {
          uint8_t avg = (uint8_t)(hr_sum[half] / hr_cnt[half]);
          s_hr_points[base_idx + half] = avg;
          if (avg < s_hr_min) s_hr_min = avg;
          if (avg > s_hr_max) s_hr_max = avg;
          s_has_hr_history = true;
        }
      }
    }
  }

  free(buf);

  // Ensure current live HR shows as the newest point if available
  if (s_hr_bpm > 0 && s_hr_points[GRAPH_BUCKETS - 1] == 0) {
    uint8_t cur = (uint8_t)(s_hr_bpm > 250 ? 250 : s_hr_bpm);
    s_hr_points[GRAPH_BUCKETS - 1] = cur;
    if (cur < s_hr_min) s_hr_min = cur;
    if (cur > s_hr_max) s_hr_max = cur;
    s_has_hr_history = true;
  }
#endif
}

static void format_slot_value(int slot_type, char *buf, size_t size) {
  switch (slot_type) {
    case SLOT_STEPS:
      if (s_steps_count >= 0) {
        format_comma_int(s_steps_count, buf, size);
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_HR:
      if (s_hr_bpm > 0) {
        snprintf(buf, size, "%d", s_hr_bpm);
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_PHONE_BAT:
      if (s_phone_battery >= 0) {
        snprintf(buf, size, "%d%%", s_phone_battery);
      } else {
        snprintf(buf, size, "--%%");
      }
      break;
    case SLOT_SUN:
      snprintf(buf, size, "%s", s_sun_time_buf);
      break;
    case SLOT_FEELS:
      if (s_weather_feels != 999) {
        snprintf(buf, size, "%d°", s_weather_feels);
      } else {
        snprintf(buf, size, "--°");
      }
      break;
    case SLOT_PRECIP:
      if (s_weather_precip >= 0) {
        snprintf(buf, size, "%d%%", s_weather_precip);
      } else {
        snprintf(buf, size, "--%%");
      }
      break;
    case SLOT_WIND:
      if (s_weather_wind >= 0) {
        snprintf(buf, size, "%d%s", s_weather_wind, s_use_metric ? "k" : "m");
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_SLEEP:
      if (s_sleep_minutes > 0) {
        snprintf(buf, size, "%dh%02d", s_sleep_minutes / 60, s_sleep_minutes % 60);
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_DISTANCE:
      if (s_distance_meters >= 0) {
        int tenths = s_use_metric
            ? (s_distance_meters / 100)
            : ((s_distance_meters * 10) / 1609);
        snprintf(buf, size, "%d.%d%s", tenths / 10, tenths % 10, s_use_metric ? "k" : "mi");
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_ACTIVE:
      if (s_active_minutes >= 0) {
        snprintf(buf, size, "%dm", s_active_minutes);
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_CALORIES:
      if (s_calories_total > 0) {
        format_comma_int(s_calories_total, buf, size);
      } else {
        snprintf(buf, size, "--");
      }
      break;
    case SLOT_OFF:
    default:
      buf[0] = '\0';
      break;
  }
}

static void refresh_all_slots(void) {
  for (int i = 0; i < SLOT_COUNT; i++) {
    format_slot_value(s_slots[i], s_slot_bufs[i], sizeof(s_slot_bufs[i]));
    if (s_slot_layers[i]) {
      text_layer_set_text(s_slot_layers[i], s_slot_bufs[i]);
    }
  }
  if (s_canvas_layer)  layer_mark_dirty(s_canvas_layer);
  if (s_overlay_layer && s_active_overlay != OVERLAY_NONE) {
    layer_mark_dirty(s_overlay_layer);
  }
}

static void apply_theme(void) {
  if (s_theme_index < 0 || s_theme_index >= THEME_COUNT) {
    s_theme_index = 0;
  }
  s_theme = get_theme_palette(s_theme_index);

  if (s_main_window)     window_set_background_color(s_main_window, s_theme.bg);
  if (s_date_layer)      text_layer_set_text_color(s_date_layer, s_theme.text_muted);
  if (s_battery_layer)   text_layer_set_text_color(s_battery_layer, s_theme.text_muted);
  if (s_time_layer)      text_layer_set_text_color(s_time_layer, s_theme.text_main);
  if (s_temp_layer)      text_layer_set_text_color(s_temp_layer, s_theme.text_main);
  if (s_cond_layer)      text_layer_set_text_color(s_cond_layer, s_theme.weather);
  for (int i = 0; i < SLOT_COUNT; i++) {
    if (s_slot_layers[i]) {
      text_layer_set_text_color(s_slot_layers[i], s_theme.text_main);
    }
  }
  if (s_cal_time_layer)  text_layer_set_text_color(s_cal_time_layer, s_theme.cal_header_text);
  if (s_cal_title_layer) text_layer_set_text_color(s_cal_title_layer, s_theme.card_title);

  if (s_canvas_layer)  layer_mark_dirty(s_canvas_layer);
  if (s_overlay_layer) layer_mark_dirty(s_overlay_layer);
}

// ----------------------------------------------------------------------------
// Vector icons (shared between main clock & expanded overlays)
// ----------------------------------------------------------------------------
static void draw_quiet_time_moon(GContext *ctx, int cx, int cy) {
  graphics_context_set_fill_color(ctx, s_theme.sun);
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
      graphics_context_set_fill_color(ctx, s_theme.sun);
      graphics_fill_circle(ctx, GPoint(cx, cy), 5);
      graphics_context_set_stroke_color(ctx, s_theme.sun);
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
      graphics_context_set_fill_color(ctx, s_theme.sun);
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
        graphics_context_set_stroke_color(ctx, s_theme.sun);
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

static void draw_sun_arrow_icon(GContext *ctx, int cx, int cy, bool is_rise) {
  graphics_context_set_fill_color(ctx, s_theme.sun);
  graphics_fill_circle(ctx, GPoint(cx, cy + 3), 4);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, GRect(cx - 6, cy + 4, 12, 5), 0, GCornerNone);
  graphics_context_set_stroke_color(ctx, s_theme.sun);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_line(ctx, GPoint(cx - 7, cy + 4), GPoint(cx + 7, cy + 4));
  graphics_draw_line(ctx, GPoint(cx, cy - 7), GPoint(cx, cy - 2));
  if (is_rise) {
    graphics_draw_line(ctx, GPoint(cx - 3, cy - 4), GPoint(cx, cy - 7));
    graphics_draw_line(ctx, GPoint(cx + 3, cy - 4), GPoint(cx, cy - 7));
  } else {
    graphics_draw_line(ctx, GPoint(cx - 3, cy - 5), GPoint(cx, cy - 2));
    graphics_draw_line(ctx, GPoint(cx + 3, cy - 5), GPoint(cx, cy - 2));
  }
}

static void draw_slot_icon(GContext *ctx, int slot_type, int cx, int cy) {
  switch (slot_type) {
    case SLOT_STEPS: {
      graphics_context_set_fill_color(ctx, s_theme.steps);
      graphics_fill_rect(ctx, GRect(cx - 5, cy - 6, 4, 6), 2, GCornersAll);
      graphics_fill_rect(ctx, GRect(cx - 5, cy + 1, 4, 3), 1, GCornersAll);
      graphics_fill_rect(ctx, GRect(cx + 1, cy - 3, 4, 6), 2, GCornersAll);
      graphics_fill_rect(ctx, GRect(cx + 1, cy + 4, 4, 3), 1, GCornersAll);
      break;
    }
    case SLOT_HR: {
      graphics_context_set_fill_color(ctx, s_theme.hr);
      graphics_fill_circle(ctx, GPoint(cx - 3, cy - 2), 4);
      graphics_fill_circle(ctx, GPoint(cx + 3, cy - 2), 4);
      GPoint tri_pts[3] = {
        GPoint(cx - 7, cy - 1),
        GPoint(cx + 7, cy - 1),
        GPoint(cx,     cy + 7)
      };
      GPathInfo tri_info = { .num_points = 3, .points = tri_pts };
      GPath *tri = gpath_create(&tri_info);
      gpath_draw_filled(ctx, tri);
      gpath_destroy(tri);
      break;
    }
    case SLOT_PHONE_BAT: {
      graphics_context_set_stroke_color(ctx, s_theme.weather);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_round_rect(ctx, GRect(cx - 5, cy - 7, 10, 15), 2);
      graphics_context_set_fill_color(ctx, s_theme.weather);
      graphics_fill_rect(ctx, GRect(cx - 2, cy - 5, 4, 1), 0, GCornerNone);
      graphics_fill_rect(ctx, GRect(cx - 1, cy + 5, 2, 1), 0, GCornerNone);
      GColor fill = s_theme.bat_ok;
      int pct = s_phone_battery >= 0 ? s_phone_battery : 50;
      if (pct <= 20) fill = s_theme.bat_low;
      else if (pct <= 40) fill = s_theme.bat_warn;
      int h = (pct * 7) / 100;
      if (h < 1 && pct > 0) h = 1;
      graphics_context_set_fill_color(ctx, fill);
      graphics_fill_rect(ctx, GRect(cx - 3, cy + 4 - h, 6, h), 0, GCornerNone);
      break;
    }
    case SLOT_SUN:
      draw_sun_arrow_icon(ctx, cx, cy, s_sun_is_rise);
      break;
    case SLOT_FEELS: {
      graphics_context_set_fill_color(ctx, s_theme.weather);
      graphics_fill_circle(ctx, GPoint(cx, cy + 4), 4);
      graphics_fill_rect(ctx, GRect(cx - 2, cy - 6, 4, 9), 2, GCornersTop);
      graphics_context_set_fill_color(ctx, s_theme.hr);
      graphics_fill_circle(ctx, GPoint(cx, cy + 4), 2);
      graphics_fill_rect(ctx, GRect(cx - 1, cy - 2, 2, 5), 0, GCornerNone);
      break;
    }
    case SLOT_PRECIP: {
      graphics_context_set_fill_color(ctx, s_theme.weather);
      graphics_fill_circle(ctx, GPoint(cx, cy + 2), 5);
      GPoint drop_pts[3] = {
        GPoint(cx - 5, cy + 1),
        GPoint(cx + 5, cy + 1),
        GPoint(cx,     cy - 7)
      };
      GPathInfo drop_info = { .num_points = 3, .points = drop_pts };
      GPath *drop = gpath_create(&drop_info);
      gpath_draw_filled(ctx, drop);
      gpath_destroy(drop);
      break;
    }
    case SLOT_WIND: {
      graphics_context_set_stroke_color(ctx, s_theme.weather);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_line(ctx, GPoint(cx - 6, cy - 4), GPoint(cx + 4, cy - 4));
      graphics_draw_line(ctx, GPoint(cx - 6, cy),     GPoint(cx + 6, cy));
      graphics_draw_line(ctx, GPoint(cx - 4, cy + 4), GPoint(cx + 3, cy + 4));
      break;
    }
    case SLOT_SLEEP: {
      graphics_context_set_fill_color(ctx, s_theme.weather);
      graphics_fill_circle(ctx, GPoint(cx, cy), 6);
      graphics_context_set_fill_color(ctx, s_theme.bg);
      graphics_fill_circle(ctx, GPoint(cx + 3, cy - 2), 5);
      break;
    }
    case SLOT_DISTANCE: {
      graphics_context_set_stroke_color(ctx, s_theme.steps);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_line(ctx, GPoint(cx - 4, cy + 4), GPoint(cx + 4, cy - 4));
      graphics_context_set_fill_color(ctx, s_theme.steps);
      graphics_fill_circle(ctx, GPoint(cx - 4, cy + 4), 2);
      graphics_fill_circle(ctx, GPoint(cx + 4, cy - 4), 3);
      break;
    }
    case SLOT_ACTIVE: {
      graphics_context_set_stroke_color(ctx, s_theme.sun);
      graphics_context_set_stroke_width(ctx, 2);
      graphics_draw_line(ctx, GPoint(cx + 2, cy - 7), GPoint(cx - 3, cy));
      graphics_draw_line(ctx, GPoint(cx - 3, cy),     GPoint(cx + 3, cy));
      graphics_draw_line(ctx, GPoint(cx + 3, cy),     GPoint(cx - 2, cy + 7));
      break;
    }
    case SLOT_CALORIES: {
      graphics_context_set_fill_color(ctx, s_theme.hr);
      graphics_fill_circle(ctx, GPoint(cx, cy + 2), 5);
      GPoint flame_pts[3] = {
        GPoint(cx - 5, cy + 1),
        GPoint(cx + 5, cy + 1),
        GPoint(cx,     cy - 7)
      };
      GPathInfo flame_info = { .num_points = 3, .points = flame_pts };
      GPath *flame = gpath_create(&flame_info);
      gpath_draw_filled(ctx, flame);
      gpath_destroy(flame);
      graphics_context_set_fill_color(ctx, s_theme.sun);
      graphics_fill_circle(ctx, GPoint(cx, cy + 3), 2);
      break;
    }
    case SLOT_OFF:
    default:
      break;
  }
}

// ----------------------------------------------------------------------------
// Main clock canvas
// ----------------------------------------------------------------------------
static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Top status bar
  graphics_context_set_fill_color(ctx, s_bt_connected ? s_theme.weather : s_theme.bat_low);
  graphics_fill_circle(ctx, GPoint(PAD_X + 4, 11), 3);

  if (s_quiet_time) {
    draw_quiet_time_moon(ctx, 118, 11);
  }

  draw_battery_icon(ctx, SCREEN_W - PAD_X - 24, 6, s_battery_pct, s_battery_charging);

  // Horizontal dividers
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(PAD_X, 22),  GPoint(SCREEN_W - PAD_X, 22));
  graphics_draw_line(ctx, GPoint(PAD_X, 82),  GPoint(SCREEN_W - PAD_X, 82));
  graphics_draw_line(ctx, GPoint(PAD_X, 138), GPoint(SCREEN_W - PAD_X, 138));

  // Vertical axis divider at x = 99
  graphics_draw_line(ctx, GPoint(99, 86), GPoint(99, 134));
  if (s_slots[2] != SLOT_OFF && s_slots[3] != SLOT_OFF) {
    graphics_draw_line(ctx, GPoint(99, 142), GPoint(99, 166));
  }

  // Weather icon + 4 Configurable Slot icons
  draw_weather_icon(ctx, 18, 100, s_weather_icon);
  draw_slot_icon(ctx, s_slots[0], 111, 100);
  draw_slot_icon(ctx, s_slots[1], 111, 125);
  draw_slot_icon(ctx, s_slots[2], 14,  154);
  draw_slot_icon(ctx, s_slots[3], 111, 154);

  // Bottom Calendar Appointment Card
  if (!s_quick_view_active) {
    GRect card_rect = GRect(PAD_X, 170, SCREEN_W - (PAD_X * 2), 55);
    graphics_context_set_fill_color(ctx, s_theme.card_bg);
    graphics_fill_rect(ctx, card_rect, 4, GCornersAll);

    GRect header_rect = GRect(PAD_X, 170, SCREEN_W - (PAD_X * 2), 21);
    graphics_context_set_fill_color(ctx, s_theme.cal_accent);
    graphics_fill_rect(ctx, header_rect, 4, GCornersTop);
  }
}

// ----------------------------------------------------------------------------
// Expanded Overlay Views (Weather Forecast, Steps + HR Graphs, 3-Event Agenda)
// ----------------------------------------------------------------------------
static void draw_overlay_header(GContext *ctx, const char *title) {
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_W, 24), 0, GCornerNone);

  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_context_set_text_color(ctx, s_theme.cal_header_text);
  graphics_draw_text(ctx, s_time_buf, f18, GRect(6, 0, 80, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, title, f18, GRect(90, 0, 104, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void draw_weather_overlay(GContext *ctx) {
  draw_overlay_header(ctx, "WEATHER");

  GFont f28 = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f14 = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);

  // Current summary (y = 26..82)
  draw_weather_icon(ctx, 22, 48, s_weather_icon);

  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, s_temp_buf, f28, GRect(42, 24, 64, 32),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, s_theme.weather);
  graphics_draw_text(ctx, weather_icon_name(s_weather_icon), f18, GRect(8, 57, 102, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Right metrics: Feels-like, Wind, Rain %
  char stat_buf[20];
  graphics_context_set_text_color(ctx, s_theme.text_main);
  if (s_weather_feels != 999) {
    snprintf(stat_buf, sizeof(stat_buf), "FL %d°", s_weather_feels);
  } else {
    snprintf(stat_buf, sizeof(stat_buf), "FL --");
  }
  graphics_draw_text(ctx, stat_buf, f14, GRect(112, 27, 83, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  if (s_weather_wind >= 0) {
    snprintf(stat_buf, sizeof(stat_buf), "W %d%s", s_weather_wind, s_use_metric ? "kmh" : "mph");
  } else {
    snprintf(stat_buf, sizeof(stat_buf), "W --");
  }
  graphics_draw_text(ctx, stat_buf, f14, GRect(112, 45, 83, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  if (s_weather_precip >= 0) {
    snprintf(stat_buf, sizeof(stat_buf), "Rain %d%%", s_weather_precip);
  } else {
    snprintf(stat_buf, sizeof(stat_buf), "Rain --");
  }
  graphics_context_set_text_color(ctx, s_theme.weather);
  graphics_draw_text(ctx, stat_buf, f14, GRect(112, 63, 83, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Divider
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(PAD_X, 84), GPoint(SCREEN_W - PAD_X, 84));

  // Hourly forecast 4-column visual strip (y = 87..192)
  if (s_hourly_count > 0) {
    int t_min = s_hourly[0].temp;
    int t_max = s_hourly[0].temp;
    for (int i = 1; i < s_hourly_count; i++) {
      if (s_hourly[i].temp < t_min) t_min = s_hourly[i].temp;
      if (s_hourly[i].temp > t_max) t_max = s_hourly[i].temp;
    }
    int span = t_max - t_min;
    if (span < 4) span = 4;

    int col_w = (SCREEN_W - 10) / s_hourly_count;
    for (int i = 0; i < s_hourly_count; i++) {
      int x0 = 5 + i * col_w;
      int cx = x0 + col_w / 2;

      // Hour label
      graphics_context_set_text_color(ctx, s_theme.text_muted);
      graphics_draw_text(ctx, s_hourly[i].label, f14, GRect(x0, 86, col_w, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

      // Weather icon
      draw_weather_icon(ctx, cx, 114, s_hourly[i].icon);

      // Scaled temp bar (height 8..28 px inside y=130..158)
      int bar_h = 8 + ((s_hourly[i].temp - t_min) * 20) / span;
      graphics_context_set_fill_color(ctx, s_theme.weather);
      graphics_fill_rect(ctx, GRect(cx - 7, 158 - bar_h, 14, bar_h), 2, GCornersTop);

      // Temperature
      char tbuf[8];
      snprintf(tbuf, sizeof(tbuf), "%d°", s_hourly[i].temp);
      graphics_context_set_text_color(ctx, s_theme.text_main);
      graphics_draw_text(ctx, tbuf, f18, GRect(x0, 157, col_w, 20),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

      // Rain %
      char rbuf[8];
      snprintf(rbuf, sizeof(rbuf), "%d%%", s_hourly[i].rain);
      graphics_context_set_text_color(ctx, s_theme.weather);
      graphics_draw_text(ctx, rbuf, f14, GRect(x0, 177, col_w, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    }
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "Syncing forecast...", f18, GRect(10, 126, 180, 24),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  // Bottom sunrise / sunset bar (y = 198..224)
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(PAD_X, 198), GPoint(SCREEN_W - PAD_X, 198));

  draw_sun_arrow_icon(ctx, 18, 212, true);
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, s_sun_rise_buf, f18, GRect(30, 201, 66, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  draw_sun_arrow_icon(ctx, 114, 212, false);
  graphics_draw_text(ctx, s_sun_set_buf, f18, GRect(126, 201, 68, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}

static void draw_health_overlay(GContext *ctx) {
  draw_overlay_header(ctx, "HEALTH");

  GFont f24 = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f14 = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);

  // ---- Top half: Steps 12-hour bar chart (y = 26..124) ----
  draw_slot_icon(ctx, SLOT_STEPS, 15, 41);

  char num_buf[20];
  format_slot_value(SLOT_STEPS, num_buf, sizeof(num_buf));
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, num_buf, f24, GRect(28, 24, 92, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Distance walked right-aligned beside steps
  char dist_buf[16];
  format_slot_value(SLOT_DISTANCE, dist_buf, sizeof(dist_buf));
  graphics_context_set_text_color(ctx, s_theme.steps);
  graphics_draw_text(ctx, dist_buf, f18, GRect(120, 29, 74, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // 12 vertical bars inside x=10..190, y=56..106 (50px tall)
  const int chart_x = 10;
  const int chart_w = 180;
  const int bar_bottom = 106;
  const int bar_max_h = 48;

  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(chart_x, bar_bottom), GPoint(chart_x + chart_w, bar_bottom));

  if (s_steps_bar_max > 0) {
    int slot_w = chart_w / GRAPH_BUCKETS; // 15px per bar slot
    for (int i = 0; i < GRAPH_BUCKETS; i++) {
      int h = (int)(((uint32_t)s_steps_bars[i] * bar_max_h) / s_steps_bar_max);
      if (s_steps_bars[i] > 0 && h < 3) h = 3;
      if (h > 0) {
        graphics_context_set_fill_color(ctx, s_theme.steps);
        graphics_fill_rect(ctx, GRect(chart_x + i * slot_w + 2, bar_bottom - h, slot_w - 4, h),
                           1, GCornersTop);
      }
    }
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "No step history yet", f14, GRect(10, 74, 180, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  graphics_context_set_text_color(ctx, s_theme.text_muted);
  graphics_draw_text(ctx, "-12h", f14, GRect(10, 106, 40, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, "-6h", f14, GRect(80, 106, 40, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, "NOW", f14, GRect(150, 106, 40, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Mid divider
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_draw_line(ctx, GPoint(PAD_X, 125), GPoint(SCREEN_W - PAD_X, 125));

  // ---- Bottom half: Heart Rate 6-hour sparkline (y = 127..225) ----
  draw_slot_icon(ctx, SLOT_HR, 15, 143);

  format_slot_value(SLOT_HR, num_buf, sizeof(num_buf));
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, num_buf, f24, GRect(28, 126, 62, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  if (s_has_hr_history) {
    char rng_buf[20];
    snprintf(rng_buf, sizeof(rng_buf), "%d-%d", (int)s_hr_min, (int)s_hr_max);
    graphics_context_set_text_color(ctx, s_theme.hr);
    graphics_draw_text(ctx, rng_buf, f18, GRect(94, 131, 100, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }

  const int hr_top = 160;
  const int hr_bottom = 207;
  const int hr_h = hr_bottom - hr_top;

  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(chart_x, hr_bottom), GPoint(chart_x + chart_w, hr_bottom));

  if (s_has_hr_history) {
    int y_min = s_hr_min > 5 ? (int)s_hr_min - 5 : 0;
    int y_max = (int)s_hr_max + 5;
    int y_span = y_max - y_min;
    if (y_span < 10) y_span = 10;

    int prev_x = -1;
    int prev_y = -1;
    int step_x = chart_w / (GRAPH_BUCKETS - 1);

    for (int i = 0; i < GRAPH_BUCKETS; i++) {
      if (s_hr_points[i] == 0) continue;
      int px = chart_x + i * step_x;
      int py = hr_bottom - (((int)s_hr_points[i] - y_min) * hr_h) / y_span;
      if (py < hr_top) py = hr_top;
      if (py > hr_bottom - 2) py = hr_bottom - 2;

      if (prev_x >= 0) {
        graphics_context_set_stroke_color(ctx, s_theme.hr);
        graphics_context_set_stroke_width(ctx, 2);
        graphics_draw_line(ctx, GPoint(prev_x, prev_y), GPoint(px, py));
      }
      graphics_context_set_fill_color(ctx, s_theme.text_main);
      graphics_fill_circle(ctx, GPoint(px, py), 2);
      prev_x = px;
      prev_y = py;
    }
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "No HR history yet", f14, GRect(10, 175, 180, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  graphics_context_set_text_color(ctx, s_theme.text_muted);
  graphics_draw_text(ctx, "-6h", f14, GRect(10, 208, 40, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, "-3h", f14, GRect(80, 208, 40, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, "NOW", f14, GRect(150, 208, 40, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void draw_agenda_overlay(GContext *ctx) {
  draw_overlay_header(ctx, "AGENDA");

  GFont f24 = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f14 = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);

  // Featured next appointment card (y = 29..124)
  graphics_context_set_fill_color(ctx, s_theme.card_bg);
  graphics_fill_rect(ctx, GRect(PAD_X, 29, SCREEN_W - PAD_X * 2, 95), 4, GCornersAll);
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(PAD_X, 29, 4, 95), 2, GCornersLeft);

  const char *time_hdr = (s_cal_range_buf[0] != '\0') ? s_cal_range_buf : s_cal_time_buf;
  graphics_context_set_text_color(ctx, s_theme.sun);
  graphics_draw_text(ctx, time_hdr, f18, GRect(PAD_X + 10, 31, SCREEN_W - PAD_X * 2 - 14, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Full wrapped title (up to 2 lines if no location, or 1–2 lines with location)
  int title_h = (s_cal_loc_buf[0] != '\0') ? 48 : 66;
  graphics_context_set_text_color(ctx, s_theme.card_title);
  graphics_draw_text(ctx, s_cal_title_buf, f24, GRect(PAD_X + 10, 52, SCREEN_W - PAD_X * 2 - 14, title_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  if (s_cal_loc_buf[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.weather);
    graphics_draw_text(ctx, s_cal_loc_buf, f18, GRect(PAD_X + 10, 100, SCREEN_W - PAD_X * 2 - 14, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }

  // Up next: Events #2 and #3 (y = 130..224)
  if (s_cal2_title_buf[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.sun);
    graphics_draw_text(ctx, s_cal2_time_buf, f14, GRect(PAD_X + 4, 130, SCREEN_W - PAD_X * 2 - 8, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, s_cal2_title_buf, f18, GRect(PAD_X + 4, 146, SCREEN_W - PAD_X * 2 - 8, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "No more events upcoming", f18, GRect(PAD_X + 4, 148, SCREEN_W - PAD_X * 2 - 8, 24),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  if (s_cal3_title_buf[0] != '\0') {
    graphics_context_set_stroke_color(ctx, s_theme.divider);
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_line(ctx, GPoint(PAD_X, 175), GPoint(SCREEN_W - PAD_X, 175));

    graphics_context_set_text_color(ctx, s_theme.sun);
    graphics_draw_text(ctx, s_cal3_time_buf, f14, GRect(PAD_X + 4, 179, SCREEN_W - PAD_X * 2 - 8, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, s_cal3_title_buf, f18, GRect(PAD_X + 4, 195, SCREEN_W - PAD_X * 2 - 8, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }
}

static void overlay_update_proc(Layer *layer, GContext *ctx) {
  if (s_active_overlay == OVERLAY_NONE) return;

  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  switch (s_active_overlay) {
    case OVERLAY_WEATHER:
      draw_weather_overlay(ctx);
      break;
    case OVERLAY_HEALTH:
      draw_health_overlay(ctx);
      break;
    case OVERLAY_AGENDA:
      draw_agenda_overlay(ctx);
      break;
    default:
      break;
  }
}

// ----------------------------------------------------------------------------
// Overlay lifecycle & TouchService
// ----------------------------------------------------------------------------
static void overlay_timeout_cb(void *context) {
  s_overlay_timer = NULL;
  close_overlay(false);
}

static void close_overlay(bool haptic) {
  if (s_overlay_timer) {
    app_timer_cancel(s_overlay_timer);
    s_overlay_timer = NULL;
  }
  if (s_active_overlay == OVERLAY_NONE) return;

  s_active_overlay = OVERLAY_NONE;
  if (s_overlay_layer) {
    layer_set_hidden(s_overlay_layer, true);
  }
  if (haptic) {
    trigger_micro_tick(10);
  }
}

static void open_overlay(OverlayType type, bool haptic) {
  if (type == OVERLAY_NONE) {
    close_overlay(haptic);
    return;
  }
  if (type == OVERLAY_HEALTH) {
    load_health_graphs();
  }

  s_active_overlay = type;
  if (s_overlay_layer) {
    layer_set_hidden(s_overlay_layer, false);
    layer_mark_dirty(s_overlay_layer);
  }

  if (s_overlay_timer) {
    app_timer_cancel(s_overlay_timer);
  }
  s_overlay_timer = app_timer_register(OVERLAY_TIMEOUT_MS, overlay_timeout_cb, NULL);

  if (haptic) {
    trigger_micro_tick(15);
  }
}

static OverlayType overlay_for_slot_type(int slot_type) {
  switch (slot_type) {
    case SLOT_SUN:
    case SLOT_FEELS:
    case SLOT_PRECIP:
    case SLOT_WIND:
      return OVERLAY_WEATHER;
    case SLOT_STEPS:
    case SLOT_HR:
    case SLOT_SLEEP:
    case SLOT_DISTANCE:
    case SLOT_ACTIVE:
    case SLOT_CALORIES:
      return OVERLAY_HEALTH;
    default:
      return OVERLAY_NONE;
  }
}

static void touch_handler(const TouchEvent *event, void *context) {
  if (!event || !s_touch_enabled) return;

  // Ignore unarmed/idle contact so sleeves or backlight taps don't open overlays
  if (event->non_navigational) {
    s_touch_down = false;
    return;
  }

  if (event->type == TouchEvent_Touchdown) {
    s_touch_down = true;
    s_touch_start_x = event->x;
    s_touch_start_y = event->y;
    return;
  }

  if (event->type == TouchEvent_Liftoff && s_touch_down) {
    s_touch_down = false;
    int dx = abs((int)event->x - (int)s_touch_start_x);
    int dy = abs((int)event->y - (int)s_touch_start_y);

    // If an overlay is open, tap or swipe anywhere closes it cleanly
    if (s_active_overlay != OVERLAY_NONE) {
      close_overlay(true);
      return;
    }

    // Require a clean tap (drift < 20px) to open an overlay from the main clock
    if (dx >= 20 || dy >= 20) return;

    int16_t tx = event->x;
    int16_t ty = event->y;

    // Top bar & Hero Clock (y < 82) is a safe no-op zone
    if (ty < 82) return;

    if (ty < 138) {
      open_overlay(tx < 99 ? OVERLAY_WEATHER : OVERLAY_HEALTH, true);
    } else if (ty < 170) {
      int slot_idx = (tx < 99) ? 2 : 3;
      OverlayType target = overlay_for_slot_type(s_slots[slot_idx]);
      if (target != OVERLAY_NONE) {
        open_overlay(target, true);
      }
    } else if (!s_quick_view_active) {
      open_overlay(OVERLAY_AGENDA, true);
    }
  }
}

static void sync_touch_subscription(void) {
  if (s_touch_enabled && touch_service_is_enabled()) {
    if (!s_touch_subscribed) {
      touch_service_subscribe(touch_handler, NULL);
      s_touch_subscribed = true;
    }
  } else {
    if (s_touch_subscribed) {
      touch_service_unsubscribe();
      s_touch_subscribed = false;
    }
    close_overlay(false);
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
  if (s_overlay_layer && s_active_overlay != OVERLAY_NONE) {
    layer_mark_dirty(s_overlay_layer);
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time(tick_time);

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

static void update_health_metrics(void) {
#ifdef PBL_HEALTH
  time_t now = time(NULL);
  time_t day_start = time_start_of_today();

  HealthServiceAccessibilityMask hr_mask =
      health_service_metric_aggregate_averaged_accessible(
          HealthMetricHeartRateBPM, now, now,
          HealthAggregationAvg, HealthServiceTimeScopeOnce);
  if (hr_mask & HealthServiceAccessibilityMaskAvailable) {
    HealthValue bpm = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (bpm <= 0) {
      bpm = health_service_peek_current_value(HealthMetricHeartRateRawBPM);
    }
    s_hr_bpm = bpm > 0 ? (int)bpm : -1;
  } else {
    s_hr_bpm = -1;
  }

  if (health_service_metric_accessible(HealthMetricStepCount, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    s_steps_count = (int)health_service_sum_today(HealthMetricStepCount);
  }

  if (health_service_metric_accessible(HealthMetricWalkedDistanceMeters, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    s_distance_meters = (int)health_service_sum_today(HealthMetricWalkedDistanceMeters);
  }

  if (health_service_metric_accessible(HealthMetricActiveSeconds, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    s_active_minutes = (int)(health_service_sum_today(HealthMetricActiveSeconds) / 60);
  }

  if (health_service_metric_accessible(HealthMetricSleepSeconds, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    s_sleep_minutes = (int)(health_service_sum_today(HealthMetricSleepSeconds) / 60);
  }

  int total_kcal = 0;
  bool has_kcal = false;
  if (health_service_metric_accessible(HealthMetricRestingKCalories, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    total_kcal += (int)health_service_sum_today(HealthMetricRestingKCalories);
    has_kcal = true;
  }
  if (health_service_metric_accessible(HealthMetricActiveKCalories, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    total_kcal += (int)health_service_sum_today(HealthMetricActiveKCalories);
    has_kcal = true;
  }
  if (has_kcal) {
    s_calories_total = total_kcal;
  }
#endif
  refresh_all_slots();
}

#ifdef PBL_HEALTH
static void health_handler(HealthEventType event, void *context) {
  if (event == HealthEventHeartRateUpdate ||
      event == HealthEventMovementUpdate ||
      event == HealthEventSleepUpdate ||
      event == HealthEventSignificantUpdate) {
    update_health_metrics();
  }
}
#endif

static void unobstructed_change_handler(AnimationProgress progress, void *context) {
  Layer *root = window_get_root_layer(s_main_window);
  GRect full = layer_get_bounds(root);
  GRect unobstructed = layer_get_unobstructed_bounds(root);

  s_quick_view_active = (unobstructed.size.h < full.size.h);
  if (s_quick_view_active) {
    close_overlay(false);
  }
  layer_set_hidden(text_layer_get_layer(s_cal_time_layer), s_quick_view_active);
  layer_set_hidden(text_layer_get_layer(s_cal_title_layer), s_quick_view_active);
  layer_mark_dirty(s_canvas_layer);
}

// ----------------------------------------------------------------------------
// AppMessage handlers (Weather, Phone Battery, 3-Event Agenda, & Clay Settings)
// ----------------------------------------------------------------------------
static int clamp_slot(int v, int fallback) {
  return (v >= SLOT_OFF && v <= SLOT_CALORIES) ? v : fallback;
}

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

  Tuple *hourly_t = dict_find(iter, MESSAGE_KEY_WeatherHourly);
  if (hourly_t && hourly_t->type == TUPLE_CSTRING) {
    snprintf(s_hourly_raw, sizeof(s_hourly_raw), "%s", hourly_t->value->cstring);
    parse_hourly_forecast(s_hourly_raw);
    persist_write_string(PERSIST_KEY_WEATHER_HOURLY, s_hourly_raw);
  }

  Tuple *feels_t = dict_find(iter, MESSAGE_KEY_WeatherFeelsLike);
  if (feels_t) {
    s_weather_feels = (int)feels_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_FEELS, s_weather_feels);
  }

  Tuple *wind_t = dict_find(iter, MESSAGE_KEY_WeatherWind);
  if (wind_t) {
    s_weather_wind = (int)wind_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_WIND, s_weather_wind);
  }

  Tuple *precip_t = dict_find(iter, MESSAGE_KEY_WeatherPrecip);
  if (precip_t) {
    s_weather_precip = (int)precip_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_RAIN, s_weather_precip);
  }

  Tuple *sun_time_t = dict_find(iter, MESSAGE_KEY_SunTime);
  if (sun_time_t && sun_time_t->type == TUPLE_CSTRING) {
    snprintf(s_sun_time_buf, sizeof(s_sun_time_buf), "%s", sun_time_t->value->cstring);
    persist_write_string(PERSIST_KEY_SUN_TIME, s_sun_time_buf);
  }

  Tuple *sun_rise_t = dict_find(iter, MESSAGE_KEY_SunIsRise);
  if (sun_rise_t) {
    s_sun_is_rise = (sun_rise_t->value->int32 != 0);
    persist_write_bool(PERSIST_KEY_SUN_IS_RISE, s_sun_is_rise);
  }

  Tuple *rise_str_t = dict_find(iter, MESSAGE_KEY_SunRiseStr);
  if (rise_str_t && rise_str_t->type == TUPLE_CSTRING) {
    snprintf(s_sun_rise_buf, sizeof(s_sun_rise_buf), "%s", rise_str_t->value->cstring);
    persist_write_string(PERSIST_KEY_SUN_RISE_STR, s_sun_rise_buf);
  }

  Tuple *set_str_t = dict_find(iter, MESSAGE_KEY_SunSetStr);
  if (set_str_t && set_str_t->type == TUPLE_CSTRING) {
    snprintf(s_sun_set_buf, sizeof(s_sun_set_buf), "%s", set_str_t->value->cstring);
    persist_write_string(PERSIST_KEY_SUN_SET_STR, s_sun_set_buf);
  }

  Tuple *phone_bat_t = dict_find(iter, MESSAGE_KEY_PhoneBattery);
  if (phone_bat_t) {
    s_phone_battery = (int)phone_bat_t->value->int32;
    persist_write_int(PERSIST_KEY_PHONE_BAT, s_phone_battery);
  }

  Tuple *metric_t = dict_find(iter, MESSAGE_KEY_UseMetric);
  if (metric_t) {
    s_use_metric = (metric_t->value->int32 != 0);
    persist_write_bool(PERSIST_KEY_USE_METRIC, s_use_metric);
  }

  // Agenda (next 3 appointments)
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

  Tuple *cal_range_t = dict_find(iter, MESSAGE_KEY_CalendarRange);
  if (cal_range_t && cal_range_t->type == TUPLE_CSTRING) {
    snprintf(s_cal_range_buf, sizeof(s_cal_range_buf), "%s", cal_range_t->value->cstring);
    persist_write_string(PERSIST_KEY_CAL_RANGE, s_cal_range_buf);
  }

  Tuple *cal_loc_t = dict_find(iter, MESSAGE_KEY_CalendarLocation);
  if (cal_loc_t && cal_loc_t->type == TUPLE_CSTRING) {
    snprintf(s_cal_loc_buf, sizeof(s_cal_loc_buf), "%s", cal_loc_t->value->cstring);
    persist_write_string(PERSIST_KEY_CAL_LOC, s_cal_loc_buf);
  }

  Tuple *cal2_time_t = dict_find(iter, MESSAGE_KEY_Cal2Time);
  if (cal2_time_t && cal2_time_t->type == TUPLE_CSTRING) {
    snprintf(s_cal2_time_buf, sizeof(s_cal2_time_buf), "%s", cal2_time_t->value->cstring);
    persist_write_string(PERSIST_KEY_CAL2_TIME, s_cal2_time_buf);
  }

  Tuple *cal2_title_t = dict_find(iter, MESSAGE_KEY_Cal2Title);
  if (cal2_title_t && cal2_title_t->type == TUPLE_CSTRING) {
    snprintf(s_cal2_title_buf, sizeof(s_cal2_title_buf), "%s", cal2_title_t->value->cstring);
    persist_write_string(PERSIST_KEY_CAL2_TITLE, s_cal2_title_buf);
  }

  Tuple *cal3_time_t = dict_find(iter, MESSAGE_KEY_Cal3Time);
  if (cal3_time_t && cal3_time_t->type == TUPLE_CSTRING) {
    snprintf(s_cal3_time_buf, sizeof(s_cal3_time_buf), "%s", cal3_time_t->value->cstring);
    persist_write_string(PERSIST_KEY_CAL3_TIME, s_cal3_time_buf);
  }

  Tuple *cal3_title_t = dict_find(iter, MESSAGE_KEY_Cal3Title);
  if (cal3_title_t && cal3_title_t->type == TUPLE_CSTRING) {
    snprintf(s_cal3_title_buf, sizeof(s_cal3_title_buf), "%s", cal3_title_t->value->cstring);
    persist_write_string(PERSIST_KEY_CAL3_TITLE, s_cal3_title_buf);
  }

  // Clay Settings
  Tuple *theme_t = dict_find(iter, MESSAGE_KEY_ColorTheme);
  if (theme_t) {
    s_theme_index = (int)theme_t->value->int32;
    persist_write_int(PERSIST_KEY_COLOR_THEME, s_theme_index);
    apply_theme();
  }

  Tuple *slot1_t = dict_find(iter, MESSAGE_KEY_Slot1);
  if (slot1_t) {
    s_slots[0] = clamp_slot((int)slot1_t->value->int32, SLOT_STEPS);
    persist_write_int(PERSIST_KEY_SLOT_1, s_slots[0]);
  }
  Tuple *slot2_t = dict_find(iter, MESSAGE_KEY_Slot2);
  if (slot2_t) {
    s_slots[1] = clamp_slot((int)slot2_t->value->int32, SLOT_HR);
    persist_write_int(PERSIST_KEY_SLOT_2, s_slots[1]);
  }
  Tuple *slot3_t = dict_find(iter, MESSAGE_KEY_Slot3);
  if (slot3_t) {
    s_slots[2] = clamp_slot((int)slot3_t->value->int32, SLOT_PHONE_BAT);
    persist_write_int(PERSIST_KEY_SLOT_3, s_slots[2]);
  }
  Tuple *slot4_t = dict_find(iter, MESSAGE_KEY_Slot4);
  if (slot4_t) {
    s_slots[3] = clamp_slot((int)slot4_t->value->int32, SLOT_SUN);
    persist_write_int(PERSIST_KEY_SLOT_4, s_slots[3]);
  }

  Tuple *vibe_t = dict_find(iter, MESSAGE_KEY_BtVibe);
  if (vibe_t) {
    s_bt_vibe = (vibe_t->value->int32 != 0);
    persist_write_bool(PERSIST_KEY_BT_VIBE, s_bt_vibe);
  }

  Tuple *touch_t = dict_find(iter, MESSAGE_KEY_TouchEnabled);
  if (touch_t) {
    s_touch_enabled = (touch_t->value->int32 != 0);
    persist_write_bool(PERSIST_KEY_TOUCH_ENABLED, s_touch_enabled);
    sync_touch_subscription();
  }

  // Dev/emulator helper to preview overlays directly
  Tuple *dbg_t = dict_find(iter, MESSAGE_KEY_DebugOverlay);
  if (dbg_t) {
    int ov = (int)dbg_t->value->int32;
    if (ov >= OVERLAY_NONE && ov <= OVERLAY_AGENDA) {
      open_overlay((OverlayType)ov, false);
    }
  }

  refresh_all_slots();
}

static void load_cached_data(void) {
  if (persist_exists(PERSIST_KEY_COLOR_THEME)) {
    s_theme_index = (int)persist_read_int(PERSIST_KEY_COLOR_THEME);
  }
  if (persist_exists(PERSIST_KEY_BT_VIBE)) {
    s_bt_vibe = persist_read_bool(PERSIST_KEY_BT_VIBE);
  }
  if (persist_exists(PERSIST_KEY_TOUCH_ENABLED)) {
    s_touch_enabled = persist_read_bool(PERSIST_KEY_TOUCH_ENABLED);
  }
  if (persist_exists(PERSIST_KEY_USE_METRIC)) {
    s_use_metric = persist_read_bool(PERSIST_KEY_USE_METRIC);
  }
  if (persist_exists(PERSIST_KEY_SLOT_1)) {
    s_slots[0] = clamp_slot((int)persist_read_int(PERSIST_KEY_SLOT_1), SLOT_STEPS);
  }
  if (persist_exists(PERSIST_KEY_SLOT_2)) {
    s_slots[1] = clamp_slot((int)persist_read_int(PERSIST_KEY_SLOT_2), SLOT_HR);
  }
  if (persist_exists(PERSIST_KEY_SLOT_3)) {
    s_slots[2] = clamp_slot((int)persist_read_int(PERSIST_KEY_SLOT_3), SLOT_PHONE_BAT);
  }
  if (persist_exists(PERSIST_KEY_SLOT_4)) {
    s_slots[3] = clamp_slot((int)persist_read_int(PERSIST_KEY_SLOT_4), SLOT_SUN);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_TEMP)) {
    snprintf(s_temp_buf, sizeof(s_temp_buf), "%d°", (int)persist_read_int(PERSIST_KEY_WEATHER_TEMP));
  }
  if (persist_exists(PERSIST_KEY_WEATHER_COND)) {
    persist_read_string(PERSIST_KEY_WEATHER_COND, s_cond_buf, sizeof(s_cond_buf));
  }
  if (persist_exists(PERSIST_KEY_WEATHER_ICON)) {
    s_weather_icon = (int)persist_read_int(PERSIST_KEY_WEATHER_ICON);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_HOURLY)) {
    persist_read_string(PERSIST_KEY_WEATHER_HOURLY, s_hourly_raw, sizeof(s_hourly_raw));
    parse_hourly_forecast(s_hourly_raw);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_FEELS)) {
    s_weather_feels = (int)persist_read_int(PERSIST_KEY_WEATHER_FEELS);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_WIND)) {
    s_weather_wind = (int)persist_read_int(PERSIST_KEY_WEATHER_WIND);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_RAIN)) {
    s_weather_precip = (int)persist_read_int(PERSIST_KEY_WEATHER_RAIN);
  }
  if (persist_exists(PERSIST_KEY_PHONE_BAT)) {
    s_phone_battery = (int)persist_read_int(PERSIST_KEY_PHONE_BAT);
  }
  if (persist_exists(PERSIST_KEY_SUN_TIME)) {
    persist_read_string(PERSIST_KEY_SUN_TIME, s_sun_time_buf, sizeof(s_sun_time_buf));
  }
  if (persist_exists(PERSIST_KEY_SUN_IS_RISE)) {
    s_sun_is_rise = persist_read_bool(PERSIST_KEY_SUN_IS_RISE);
  }
  if (persist_exists(PERSIST_KEY_SUN_RISE_STR)) {
    persist_read_string(PERSIST_KEY_SUN_RISE_STR, s_sun_rise_buf, sizeof(s_sun_rise_buf));
  }
  if (persist_exists(PERSIST_KEY_SUN_SET_STR)) {
    persist_read_string(PERSIST_KEY_SUN_SET_STR, s_sun_set_buf, sizeof(s_sun_set_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL_TIME)) {
    persist_read_string(PERSIST_KEY_CAL_TIME, s_cal_time_buf, sizeof(s_cal_time_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL_TITLE)) {
    persist_read_string(PERSIST_KEY_CAL_TITLE, s_cal_title_buf, sizeof(s_cal_title_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL_RANGE)) {
    persist_read_string(PERSIST_KEY_CAL_RANGE, s_cal_range_buf, sizeof(s_cal_range_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL_LOC)) {
    persist_read_string(PERSIST_KEY_CAL_LOC, s_cal_loc_buf, sizeof(s_cal_loc_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL2_TIME)) {
    persist_read_string(PERSIST_KEY_CAL2_TIME, s_cal2_time_buf, sizeof(s_cal2_time_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL2_TITLE)) {
    persist_read_string(PERSIST_KEY_CAL2_TITLE, s_cal2_title_buf, sizeof(s_cal2_title_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL3_TIME)) {
    persist_read_string(PERSIST_KEY_CAL3_TIME, s_cal3_time_buf, sizeof(s_cal3_time_buf));
  }
  if (persist_exists(PERSIST_KEY_CAL3_TITLE)) {
    persist_read_string(PERSIST_KEY_CAL3_TITLE, s_cal3_title_buf, sizeof(s_cal3_title_buf));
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

  // Top Bar: Date (left) & Battery % (right)
  s_date_layer = make_text_layer(
      GRect(PAD_X + 11, 0, 100, 20),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.text_muted, GTextAlignmentLeft, s_date_buf);
  s_battery_layer = make_text_layer(
      GRect(SCREEN_W - PAD_X - 75, 0, 48, 20),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.text_muted, GTextAlignmentRight, s_battery_buf);

  // Hero Digital Time (60px Emery LECO Bold)
  s_time_layer = make_text_layer(
      GRect(0, 15, SCREEN_W, 66),
      FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM, s_theme.text_main, GTextAlignmentCenter, s_time_buf);

  // Left-Upper: 28px bold Weather Temp + 18px bold Hi/Lo
  s_temp_layer = make_text_layer(
      GRect(34, 82, 64, 32),
      FONT_KEY_GOTHIC_28_BOLD, s_theme.text_main, GTextAlignmentLeft, s_temp_buf);
  s_cond_layer = make_text_layer(
      GRect(PAD_X, 114, 92, 22),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.weather, GTextAlignmentLeft, s_cond_buf);

  // 4 Configurable Stat Slots
  s_slot_layers[0] = make_text_layer(
      GRect(122, 82, 75, 32),
      FONT_KEY_GOTHIC_28_BOLD, s_theme.text_main, GTextAlignmentLeft, "");
  s_slot_layers[1] = make_text_layer(
      GRect(122, 110, 75, 28),
      FONT_KEY_GOTHIC_24_BOLD, s_theme.text_main, GTextAlignmentLeft, "");
  s_slot_layers[2] = make_text_layer(
      GRect(25, 136, 72, 32),
      FONT_KEY_GOTHIC_28_BOLD, s_theme.text_main, GTextAlignmentLeft, "");
  s_slot_layers[3] = make_text_layer(
      GRect(122, 136, 75, 32),
      FONT_KEY_GOTHIC_28_BOLD, s_theme.text_main, GTextAlignmentLeft, "");

  // Bottom Card: High-contrast header banner + 24px bold appointment title
  s_cal_time_layer = make_text_layer(
      GRect(PAD_X + 6, 168, SCREEN_W - (PAD_X * 2) - 12, 22),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.cal_header_text, GTextAlignmentLeft, s_cal_time_buf);
  s_cal_title_layer = make_text_layer(
      GRect(PAD_X + 6, 192, SCREEN_W - (PAD_X * 2) - 12, 30),
      FONT_KEY_GOTHIC_24_BOLD, s_theme.card_title, GTextAlignmentLeft, s_cal_title_buf);

  layer_add_child(root, text_layer_get_layer(s_date_layer));
  layer_add_child(root, text_layer_get_layer(s_battery_layer));
  layer_add_child(root, text_layer_get_layer(s_time_layer));
  layer_add_child(root, text_layer_get_layer(s_temp_layer));
  layer_add_child(root, text_layer_get_layer(s_cond_layer));
  for (int i = 0; i < SLOT_COUNT; i++) {
    layer_add_child(root, text_layer_get_layer(s_slot_layers[i]));
  }
  layer_add_child(root, text_layer_get_layer(s_cal_time_layer));
  layer_add_child(root, text_layer_get_layer(s_cal_title_layer));

  // Topmost full-screen overlay layer (hidden until tapped)
  s_overlay_layer = layer_create(bounds);
  layer_set_update_proc(s_overlay_layer, overlay_update_proc);
  layer_set_hidden(s_overlay_layer, true);
  layer_add_child(root, s_overlay_layer);

  // Populate initial live state
  s_quiet_time = quiet_time_is_active();
  time_t now = time(NULL);
  update_time(localtime(&now));
  battery_handler(battery_state_service_peek());
  s_bt_connected = connection_service_peek_pebble_app_connection();
  update_health_metrics();
  unobstructed_change_handler(0, NULL);
  sync_touch_subscription();
}

static void main_window_unload(Window *window) {
  close_overlay(false);
  if (s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
  }
  layer_destroy(s_overlay_layer);
  text_layer_destroy(s_date_layer);
  text_layer_destroy(s_battery_layer);
  text_layer_destroy(s_time_layer);
  text_layer_destroy(s_temp_layer);
  text_layer_destroy(s_cond_layer);
  for (int i = 0; i < SLOT_COUNT; i++) {
    text_layer_destroy(s_slot_layers[i]);
  }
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
  app_message_open(768, 64);
}

static void deinit(void) {
  close_overlay(false);
  if (s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
  }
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
