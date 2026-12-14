#include <pebble.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ============================================================================
// Docket Touch — Pebble Time 2 (emery, 200x228, 64-color) Watchapp
// Mimics the Docket watchface 1:1, with native Touchscreen + Button overlays:
//   - Tap Weather (or press UP)        -> Hourly Weather Forecast overlay
//   - Tap Steps/HR/Stats (or SELECT)   -> 12h Steps + 6h HR Graphs overlay
//   - Tap Calendar Card (or press DOWN)-> 3-Event Agenda + Location overlay
//   - Swipe Left/Right on an overlay   -> Switch between overlays
//   - Tap overlay or press BACK        -> Return to Clock (10s auto-return)
//   - Press BACK on Clock              -> Exit app
// ============================================================================

#define SCREEN_W           200
#define SCREEN_H           228
#define PAD_X              5
#define THEME_COUNT        4
#define SLOT_COUNT         4
#define DAILY_SLOTS        6
#define OVERLAY_TIMEOUT_MS 10000
#define TAP_MAX_DRAG_PX    28
#define SWIPE_MIN_PX       35
#define AGENDA_MAX_EVENTS  3
#define DETAIL_HEADER_H    24
#define DETAIL_VIEW_H      (SCREEN_H - DETAIL_HEADER_H)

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
  char day[6];
  int high;
  int low;
  int rain;
  int icon;
  int wind;
  int wind_dir;
} DailyForecast;

typedef struct {
  bool loaded;
  char title[88];
  char when[52];
  char location[76];
  char calendar[44];
  char desc[288];
} EventDetail;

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
  PERSIST_KEY_CAL_RANGE      = 24,
  PERSIST_KEY_CAL_LOC        = 25,
  PERSIST_KEY_CAL2_TIME      = 26,
  PERSIST_KEY_CAL2_TITLE     = 27,
  PERSIST_KEY_CAL3_TIME      = 28,
  PERSIST_KEY_CAL3_TITLE     = 29,
  PERSIST_KEY_WEATHER_HIGH   = 31,
  PERSIST_KEY_WEATHER_LOW    = 32,
  PERSIST_KEY_WEATHER_WDIR   = 33,
  PERSIST_KEY_WEATHER_DAILY  = 34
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

// Scrollable Single-Event Detail Window
static Window *s_detail_window;
static Layer *s_detail_header_layer;
static ScrollLayer *s_detail_scroll_layer;
static Layer *s_detail_content_layer;
static Layer *s_detail_scrollbar_layer;
static int s_detail_index             = 0;
static int s_detail_content_h         = DETAIL_VIEW_H;
static bool s_detail_visible          = false;
static bool s_detail_touch_subscribed = false;
static bool s_detail_touch_down       = false;
static bool s_detail_dragging         = false;
static int16_t s_detail_touch_start_x = 0;
static int16_t s_detail_touch_start_y = 0;
static int16_t s_detail_touch_last_y  = 0;

static EventDetail s_event_details[AGENDA_MAX_EVENTS];

// Scrollable 7-Day Weather Window
static Window *s_weather_window;
static Layer *s_weather_header_layer;
static ScrollLayer *s_weather_scroll_layer;
static Layer *s_weather_content_layer;
static Layer *s_weather_scrollbar_layer;
static int s_weather_content_h         = DETAIL_VIEW_H;
static bool s_weather_visible          = false;
static bool s_weather_touch_subscribed = false;
static bool s_weather_touch_down       = false;
static bool s_weather_dragging         = false;
static int16_t s_weather_touch_start_x = 0;
static int16_t s_weather_touch_start_y = 0;
static int16_t s_weather_touch_last_y  = 0;

// Scrollable Health Dashboard Window
static Window *s_health_window;
static Layer *s_health_header_layer;
static ScrollLayer *s_health_scroll_layer;
static Layer *s_health_content_layer;
static Layer *s_health_scrollbar_layer;
static int s_health_content_h          = 342;
static bool s_health_visible           = false;
static bool s_health_touch_subscribed  = false;
static bool s_health_touch_down        = false;
static bool s_health_dragging          = false;
static int16_t s_health_touch_start_x  = 0;
static int16_t s_health_touch_start_y  = 0;
static int16_t s_health_touch_last_y   = 0;

// State text buffers
static char s_time_buf[8]             = "00:00";
static char s_date_buf[20]            = "FRI, DEC 11";
static char s_battery_buf[8]          = "100%";
static char s_temp_buf[12]            = "--°";
static char s_cond_buf[24]            = "--/--";
static char s_slot_bufs[SLOT_COUNT][16];
static char s_sun_time_buf[12]        = "--:--";
static char s_daily_raw[192]          = "";

static char s_cal_time_buf[24]        = "CALENDAR";
static char s_cal_title_buf[48]       = "Syncing calendar...";
static char s_cal_range_buf[24]       = "";
static char s_cal_loc_buf[36]         = "";
static char s_cal2_time_buf[24]       = "";
static char s_cal2_title_buf[36]      = "";
static char s_cal3_time_buf[24]       = "";
static char s_cal3_title_buf[36]      = "";

// Parsed 6-day forecast
static DailyForecast s_daily[DAILY_SLOTS];
static int s_daily_count              = 0;

// Health pace & today's HR aggregates (populated on demand when Health opens)
static int s_steps_typical_now        = -1;
static int s_steps_typical_day        = -1;
static int s_sleep_deep_minutes       = -1;
static int s_hr_today_min             = -1;
static int s_hr_today_avg             = -1;
static int s_hr_today_max             = -1;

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
static int s_weather_high             = 999;
static int s_weather_low              = 999;
static int s_weather_feels            = 999;
static int s_weather_wind             = -1;
static int s_weather_wind_dir         = -1;
static int s_weather_precip           = -1;
static int s_phone_battery            = -1;
static bool s_sun_is_rise             = true;

static int s_steps_count              = -1;
static int s_hr_bpm                   = -1;
static int s_sleep_minutes            = -1;
static int s_distance_meters          = -1;
static int s_active_minutes           = -1;
static int s_calories_total           = -1;

static int s_minutes_since_sync       = 0;

// Overlay & touchscreen state
static OverlayType s_active_overlay   = OVERLAY_NONE;
static AppTimer *s_overlay_timer      = NULL;
static bool s_window_visible          = false;
static bool s_touch_subscribed        = false;
static bool s_touch_down              = false;
static int16_t s_touch_down_x         = 0;
static int16_t s_touch_down_y         = 0;

// Forward declarations
static void close_overlay(bool haptic);
static void open_overlay(OverlayType type, bool haptic);
static void open_event_detail(int index);
static void refresh_detail_layout(void);
static void open_weather_window(bool haptic);
static void refresh_weather_layout(void);
static void open_health_window(bool haptic);
static void refresh_health_layout(void);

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

static void request_event_detail(int index) {
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK && iter != NULL) {
    dict_write_int32(iter, MESSAGE_KEY_RequestEventDetail, index);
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

static const char *wind_dir_cardinal(int deg) {
  static const char *dirs[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
  int norm = deg % 360;
  if (norm < 0) norm += 360;
  return dirs[((norm + 22) % 360) / 45];
}

// Parse "MON,56,40,10,1,14,315|..." into s_daily[]
static void parse_daily_forecast(const char *packed) {
  s_daily_count = 0;
  if (!packed || packed[0] == '\0') return;

  const char *p = packed;
  while (*p && s_daily_count < DAILY_SLOTS) {
    DailyForecast *d = &s_daily[s_daily_count];
    d->day[0] = '\0';
    d->high = 0;
    d->low = 0;
    d->rain = 0;
    d->icon = WEATHER_ICON_CLEAR;
    d->wind = -1;
    d->wind_dir = -1;

    size_t di = 0;
    while (*p && *p != ',' && *p != '|') {
      if (di + 1 < sizeof(d->day)) d->day[di++] = *p;
      p++;
    }
    d->day[di] = '\0';
    if (*p == ',') p++;

    d->high = atoi(p);
    while (*p && *p != ',' && *p != '|') p++;
    if (*p == ',') p++;

    d->low = atoi(p);
    while (*p && *p != ',' && *p != '|') p++;
    if (*p == ',') p++;

    d->rain = atoi(p);
    while (*p && *p != ',' && *p != '|') p++;
    if (*p == ',') p++;

    d->icon = atoi(p);
    while (*p && *p != ',' && *p != '|') p++;
    if (*p == ',') {
      p++;
      d->wind = atoi(p);
      while (*p && *p != ',' && *p != '|') p++;
      if (*p == ',') {
        p++;
        d->wind_dir = atoi(p);
      }
    }
    while (*p && *p != '|') p++;
    if (*p == '|') p++;

    if (d->day[0] != '\0') {
      s_daily_count++;
    }
  }
}

static void load_health_summary(void) {
  s_steps_typical_now = -1;
  s_steps_typical_day = -1;
  s_sleep_deep_minutes = -1;
  s_hr_today_min = -1;
  s_hr_today_avg = -1;
  s_hr_today_max = -1;

#ifdef PBL_HEALTH
  time_t now = time(NULL);
  time_t day_start = time_start_of_today();
  time_t day_end = day_start + SECONDS_PER_DAY;

  // Typical steps by this time of day (weekday/weekend aware, fallback to daily)
  if (health_service_metric_averaged_accessible(
          HealthMetricStepCount, day_start, now,
          HealthServiceTimeScopeDailyWeekdayOrWeekend) &
      HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_sum_averaged(
        HealthMetricStepCount, day_start, now,
        HealthServiceTimeScopeDailyWeekdayOrWeekend);
    if (v > 0) s_steps_typical_now = (int)v;
  } else if (health_service_metric_averaged_accessible(
                 HealthMetricStepCount, day_start, now,
                 HealthServiceTimeScopeDaily) &
             HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_sum_averaged(
        HealthMetricStepCount, day_start, now,
        HealthServiceTimeScopeDaily);
    if (v > 0) s_steps_typical_now = (int)v;
  }

  // Typical full-day step goal
  if (health_service_metric_averaged_accessible(
          HealthMetricStepCount, day_start, day_end,
          HealthServiceTimeScopeDailyWeekdayOrWeekend) &
      HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_sum_averaged(
        HealthMetricStepCount, day_start, day_end,
        HealthServiceTimeScopeDailyWeekdayOrWeekend);
    if (v > 0) s_steps_typical_day = (int)v;
  } else if (health_service_metric_averaged_accessible(
                 HealthMetricStepCount, day_start, day_end,
                 HealthServiceTimeScopeDaily) &
             HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_sum_averaged(
        HealthMetricStepCount, day_start, day_end,
        HealthServiceTimeScopeDaily);
    if (v > 0) s_steps_typical_day = (int)v;
  }

  // Deep / restful sleep
  if (health_service_metric_accessible(HealthMetricSleepRestfulSeconds, day_start, now) &
      HealthServiceAccessibilityMaskAvailable) {
    s_sleep_deep_minutes = (int)(health_service_sum_today(HealthMetricSleepRestfulSeconds) / 60);
  }

  // Today's Heart Rate Min / Avg / Max via native aggregates
  if (health_service_metric_aggregate_averaged_accessible(
          HealthMetricHeartRateBPM, day_start, now,
          HealthAggregationMin, HealthServiceTimeScopeOnce) &
      HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_aggregate_averaged(
        HealthMetricHeartRateBPM, day_start, now,
        HealthAggregationMin, HealthServiceTimeScopeOnce);
    if (v > 0) s_hr_today_min = (int)v;
  }
  if (health_service_metric_aggregate_averaged_accessible(
          HealthMetricHeartRateBPM, day_start, now,
          HealthAggregationAvg, HealthServiceTimeScopeOnce) &
      HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_aggregate_averaged(
        HealthMetricHeartRateBPM, day_start, now,
        HealthAggregationAvg, HealthServiceTimeScopeOnce);
    if (v > 0) s_hr_today_avg = (int)v;
  }
  if (health_service_metric_aggregate_averaged_accessible(
          HealthMetricHeartRateBPM, day_start, now,
          HealthAggregationMax, HealthServiceTimeScopeOnce) &
      HealthServiceAccessibilityMaskAvailable) {
    HealthValue v = health_service_aggregate_averaged(
        HealthMetricHeartRateBPM, day_start, now,
        HealthAggregationMax, HealthServiceTimeScopeOnce);
    if (v > 0) s_hr_today_max = (int)v;
  }

  // Fallback: scan today's minute history if aggregates didn't populate Min/Max
  if (s_hr_today_min <= 0 || s_hr_today_max <= 0) {
    const uint32_t chunk_mins = 60;
    HealthMinuteData *buf = malloc(chunk_mins * sizeof(HealthMinuteData));
    if (buf) {
      int min_v = 999;
      int max_v = 0;
      uint32_t sum_v = 0;
      uint32_t cnt_v = 0;
      time_t cursor = day_start;
      while (cursor < now) {
        time_t t_start = cursor;
        time_t t_end = cursor + 3600;
        if (t_end > now) t_end = now;
        uint32_t count = health_service_get_minute_history(buf, chunk_mins, &t_start, &t_end);
        for (uint32_t i = 0; i < count; i++) {
          if (buf[i].is_invalid || buf[i].heart_rate_bpm == 0) continue;
          int bpm = (int)buf[i].heart_rate_bpm;
          if (bpm < min_v) min_v = bpm;
          if (bpm > max_v) max_v = bpm;
          sum_v += (uint32_t)bpm;
          cnt_v++;
        }
        cursor += 3600;
      }
      free(buf);
      if (cnt_v > 0) {
        if (s_hr_today_min <= 0) s_hr_today_min = min_v;
        if (s_hr_today_max <= 0) s_hr_today_max = max_v;
        if (s_hr_today_avg <= 0) s_hr_today_avg = (int)(sum_v / cnt_v);
      }
    }
  }

  // Ensure live BPM is bounded inside Min/Max when present
  if (s_hr_bpm > 0) {
    if (s_hr_today_min > 0 && s_hr_bpm < s_hr_today_min) s_hr_today_min = s_hr_bpm;
    if (s_hr_today_max > 0 && s_hr_bpm > s_hr_today_max) s_hr_today_max = s_hr_bpm;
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
  if (s_detail_header_layer) {
    layer_mark_dirty(s_detail_header_layer);
  }
  if (s_weather_window) {
    refresh_weather_layout();
  }
  if (s_health_window) {
    refresh_health_layout();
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
// Main clock canvas (1:1 Docket watchface layout)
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
  GRect card_rect = GRect(PAD_X, 170, SCREEN_W - (PAD_X * 2), 55);
  graphics_context_set_fill_color(ctx, s_theme.card_bg);
  graphics_fill_rect(ctx, card_rect, 4, GCornersAll);

  GRect header_rect = GRect(PAD_X, 170, SCREEN_W - (PAD_X * 2), 21);
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, header_rect, 4, GCornersTop);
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

// Crisp vector wind arrow pointing in the direction the wind is blowing (from_deg + 180)
static void draw_wind_arrow(GContext *ctx, int cx, int cy, int from_deg, GColor color) {
  int to_deg = (from_deg + 180) % 360;
  if (to_deg < 0) to_deg += 360;

  int32_t ang = (to_deg * TRIG_MAX_ANGLE) / 360;
  int32_t dx = sin_lookup(ang);
  int32_t dy = -cos_lookup(ang);

  int tip_x  = cx + (int)((dx * 7) / TRIG_MAX_RATIO);
  int tip_y  = cy + (int)((dy * 7) / TRIG_MAX_RATIO);
  int tail_x = cx - (int)((dx * 7) / TRIG_MAX_RATIO);
  int tail_y = cy - (int)((dy * 7) / TRIG_MAX_RATIO);

  int32_t left_ang  = (((to_deg + 145) % 360) * TRIG_MAX_ANGLE) / 360;
  int32_t right_ang = (((to_deg + 215) % 360) * TRIG_MAX_ANGLE) / 360;

  int l_x = tip_x + (int)((sin_lookup(left_ang) * 5) / TRIG_MAX_RATIO);
  int l_y = tip_y + (int)((-cos_lookup(left_ang) * 5) / TRIG_MAX_RATIO);
  int r_x = tip_x + (int)((sin_lookup(right_ang) * 5) / TRIG_MAX_RATIO);
  int r_y = tip_y + (int)((-cos_lookup(right_ang) * 5) / TRIG_MAX_RATIO);

  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_line(ctx, GPoint(tail_x, tail_y), GPoint(tip_x, tip_y));
  graphics_draw_line(ctx, GPoint(tip_x, tip_y), GPoint(l_x, l_y));
  graphics_draw_line(ctx, GPoint(tip_x, tip_y), GPoint(r_x, r_y));
}

static void draw_mini_drop(GContext *ctx, int cx, int cy, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_circle(ctx, GPoint(cx, cy + 2), 3);
  GPoint pts[3] = {
    GPoint(cx - 3, cy + 1),
    GPoint(cx + 3, cy + 1),
    GPoint(cx,     cy - 5)
  };
  GPathInfo info = { .num_points = 3, .points = pts };
  GPath *p = gpath_create(&info);
  gpath_draw_filled(ctx, p);
  gpath_destroy(p);
}

static int compute_weather_content_height(void) {
  int rows = s_daily_count > 0 ? s_daily_count : 1;
  int h = 95 + rows * 50 + 6;
  if (h < DETAIL_VIEW_H) h = DETAIL_VIEW_H;
  return h;
}

static void weather_header_update_proc(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_W, DETAIL_HEADER_H), 0, GCornerNone);

  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_context_set_text_color(ctx, s_theme.cal_header_text);
  graphics_draw_text(ctx, "< WEATHER", f18, GRect(6, 0, 122, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, s_time_buf, f18, GRect(128, 0, 66, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void weather_content_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  GFont f28 = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  GFont f24 = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);

  const int right_pad = 6;

  // ---- Today Hero Card (y = 3..91, 88px tall — dense 24px–28px bold) ----
  graphics_context_set_fill_color(ctx, s_theme.card_bg);
  graphics_fill_rect(ctx, GRect(PAD_X, 3, SCREEN_W - PAD_X - right_pad, 88), 4, GCornersAll);
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(PAD_X, 3, 4, 88), 2, GCornersLeft);

  // Row 1: Weather icon + 28px temp | 24px Today Hi/Lo
  draw_weather_icon(ctx, 21, 20, s_weather_icon);

  graphics_context_set_text_color(ctx, s_theme.card_title);
  graphics_draw_text(ctx, s_temp_buf, f28, GRect(35, -1, 58, 32),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char hl_buf[32];
  if (s_weather_high != 999 && s_weather_low != 999) {
    if (s_weather_high >= 100 || s_weather_low <= -10) {
      snprintf(hl_buf, sizeof(hl_buf), "%d/%d", s_weather_high, s_weather_low);
    } else {
      snprintf(hl_buf, sizeof(hl_buf), "%d°/%d°", s_weather_high, s_weather_low);
    }
  } else {
    snprintf(hl_buf, sizeof(hl_buf), "%s", s_cond_buf);
  }
  graphics_context_set_text_color(ctx, s_theme.sun);
  graphics_draw_text(ctx, hl_buf, f24, GRect(92, 3, 98, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Row 2: 24px Condition | 24px Feels-Like
  graphics_context_set_text_color(ctx, s_theme.card_title);
  graphics_draw_text(ctx, weather_icon_name(s_weather_icon), f24, GRect(12, 29, 108, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char fl_buf[24];
  if (s_weather_feels != 999) {
    snprintf(fl_buf, sizeof(fl_buf), "FL %d°", s_weather_feels);
  } else {
    snprintf(fl_buf, sizeof(fl_buf), "FL --");
  }
  graphics_context_set_text_color(ctx, s_theme.text_muted);
  graphics_draw_text(ctx, fl_buf, f24, GRect(118, 29, 72, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Row 3: Wind arrow + 24px Wind | Drop + 24px Rain %
  if (s_weather_wind >= 0) {
    if (s_weather_wind_dir >= 0) {
      draw_wind_arrow(ctx, 20, 74, s_weather_wind_dir, s_theme.sun);
    }
    char wind_buf[32];
    if (s_weather_wind_dir >= 0) {
      snprintf(wind_buf, sizeof(wind_buf), "%d%s %s",
               s_weather_wind, s_use_metric ? "k" : "m",
               wind_dir_cardinal(s_weather_wind_dir));
    } else {
      snprintf(wind_buf, sizeof(wind_buf), "%d%s",
               s_weather_wind, s_use_metric ? "k" : "m");
    }
    graphics_context_set_text_color(ctx, s_theme.weather);
    graphics_draw_text(ctx, wind_buf, f24, GRect(32, 57, 98, 28),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }

  char rain_buf[16];
  if (s_weather_precip >= 0) {
    snprintf(rain_buf, sizeof(rain_buf), "%d%%", s_weather_precip);
  } else {
    snprintf(rain_buf, sizeof(rain_buf), "--%%");
  }
  draw_mini_drop(ctx, 134, 74, s_theme.weather);
  graphics_context_set_text_color(ctx, s_theme.weather);
  graphics_draw_text(ctx, rain_buf, f24, GRect(138, 57, 52, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // ---- Next 6 Days Forecast Rows (y = 95.., 50px per row, 24px bold) ----
  if (s_daily_count > 0) {
    for (int i = 0; i < s_daily_count; i++) {
      int row_y = 95 + i * 50;
      if (i > 0) {
        graphics_context_set_stroke_color(ctx, s_theme.divider);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_line(ctx, GPoint(PAD_X, row_y), GPoint(SCREEN_W - right_pad, row_y));
      }

      // Line 1: 24px Day | Weather Icon | 24px High/Low
      graphics_context_set_text_color(ctx, s_theme.sun);
      graphics_draw_text(ctx, s_daily[i].day, f24, GRect(4, row_y - 2, 56, 28),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

      draw_weather_icon(ctx, 71, row_y + 14, s_daily[i].icon);

      char d_hl[32];
      if (s_daily[i].high >= 100 || s_daily[i].low <= -10) {
        snprintf(d_hl, sizeof(d_hl), "%d/%d", s_daily[i].high, s_daily[i].low);
      } else {
        snprintf(d_hl, sizeof(d_hl), "%d°/%d°", s_daily[i].high, s_daily[i].low);
      }
      graphics_context_set_text_color(ctx, s_theme.text_main);
      graphics_draw_text(ctx, d_hl, f24, GRect(84, row_y - 2, 108, 28),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

      // Line 2: Wind Arrow + 24px Wind | Drop + 24px Rain %
      if (s_daily[i].wind >= 0) {
        if (s_daily[i].wind_dir >= 0) {
          draw_wind_arrow(ctx, 13, row_y + 37, s_daily[i].wind_dir, s_theme.weather);
        }
        char d_wind[32];
        if (s_daily[i].wind_dir >= 0) {
          snprintf(d_wind, sizeof(d_wind), "%d%s %s",
                   s_daily[i].wind, s_use_metric ? "k" : "m",
                   wind_dir_cardinal(s_daily[i].wind_dir));
        } else {
          snprintf(d_wind, sizeof(d_wind), "%d%s",
                   s_daily[i].wind, s_use_metric ? "k" : "m");
        }
        graphics_context_set_text_color(ctx, s_theme.text_muted);
        graphics_draw_text(ctx, d_wind, f24, GRect(25, row_y + 21, 104, 28),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
      }

      char d_rain[16];
      snprintf(d_rain, sizeof(d_rain), "%d%%", s_daily[i].rain);
      draw_mini_drop(ctx, 134, row_y + 37, s_theme.weather);
      graphics_context_set_text_color(ctx, s_theme.weather);
      graphics_draw_text(ctx, d_rain, f24, GRect(138, row_y + 21, 54, 28),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
    }
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "Syncing 7-day...", f18, GRect(10, 126, 180, 24),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
}

static void weather_scrollbar_update_proc(Layer *layer, GContext *ctx) {
  if (!s_weather_scroll_layer || s_weather_content_h <= DETAIL_VIEW_H) return;

  GRect bounds = layer_get_bounds(layer);
  int track_h = bounds.size.h;
  int max_scroll = s_weather_content_h - DETAIL_VIEW_H;
  GPoint offset = scroll_layer_get_content_offset(s_weather_scroll_layer);
  int scrolled = -offset.y;
  if (scrolled < 0) scrolled = 0;
  if (scrolled > max_scroll) scrolled = max_scroll;

  int thumb_h = (DETAIL_VIEW_H * track_h) / s_weather_content_h;
  if (thumb_h < 22) thumb_h = 22;
  if (thumb_h > track_h) thumb_h = track_h;

  int thumb_y = (max_scroll > 0) ? ((scrolled * (track_h - thumb_h)) / max_scroll) : 0;

  graphics_context_set_fill_color(ctx, s_theme.divider);
  graphics_fill_rect(ctx, GRect(1, 0, 1, track_h), 0, GCornerNone);

  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, thumb_y, 3, thumb_h), 1, GCornersAll);
}

static void weather_scroll_offset_changed(ScrollLayer *scroll_layer, void *context) {
  if (s_weather_scrollbar_layer) {
    layer_mark_dirty(s_weather_scrollbar_layer);
  }
}

static void refresh_weather_layout(void) {
  if (!s_weather_scroll_layer || !s_weather_content_layer) return;

  s_weather_content_h = compute_weather_content_height();
  layer_set_frame(s_weather_content_layer, GRect(0, 0, SCREEN_W, s_weather_content_h));
  scroll_layer_set_content_size(s_weather_scroll_layer, GSize(SCREEN_W, s_weather_content_h));
  layer_mark_dirty(s_weather_content_layer);
  if (s_weather_header_layer) layer_mark_dirty(s_weather_header_layer);
  if (s_weather_scrollbar_layer) layer_mark_dirty(s_weather_scrollbar_layer);
}

static void weather_touch_handler(const TouchEvent *event, void *context) {
  if (!event || !s_touch_enabled) return;

  if (event->type == TouchEvent_Touchdown) {
    s_weather_touch_down = true;
    s_weather_dragging = false;
    s_weather_touch_start_x = event->x;
    s_weather_touch_start_y = event->y;
    s_weather_touch_last_y = event->y;
    return;
  }

  if (event->type == TouchEvent_PositionUpdate) {
    if (!s_weather_touch_down) return;
    int step_dy = (int)event->y - (int)s_weather_touch_last_y;
    s_weather_touch_last_y = event->y;

    int total_dy = (int)event->y - (int)s_weather_touch_start_y;
    if (total_dy < 0) total_dy = -total_dy;
    if (total_dy > 6) {
      s_weather_dragging = true;
    }

    if (s_weather_dragging && s_weather_scroll_layer && s_weather_content_h > DETAIL_VIEW_H) {
      GPoint off = scroll_layer_get_content_offset(s_weather_scroll_layer);
      int min_y = -(s_weather_content_h - DETAIL_VIEW_H);
      int new_y = off.y + step_dy;
      if (new_y > 0) new_y = 0;
      if (new_y < min_y) new_y = min_y;
      scroll_layer_set_content_offset(s_weather_scroll_layer, GPoint(0, new_y), false);
      if (s_weather_scrollbar_layer) {
        layer_mark_dirty(s_weather_scrollbar_layer);
      }
    }
    return;
  }

  if (event->type != TouchEvent_Liftoff || !s_weather_touch_down) {
    return;
  }
  s_weather_touch_down = false;

  if (s_weather_dragging) {
    s_weather_dragging = false;
    return;
  }

  int dx = (int)event->x - (int)s_weather_touch_start_x;
  int dy = (int)event->y - (int)s_weather_touch_start_y;
  int abs_dy = dy < 0 ? -dy : dy;

  // Tap "< WEATHER" header or swipe right -> return to clock
  if (event->y <= 28 || (dx >= SWIPE_MIN_PX && dx > abs_dy)) {
    trigger_micro_tick(10);
    window_stack_pop(true);
    return;
  }

  // Swipe left -> switch straight to Health overlay
  if (dx <= -SWIPE_MIN_PX && (-dx) > abs_dy) {
    window_stack_pop(false);
    open_overlay(OVERLAY_HEALTH, true);
  }
}

static void sync_weather_touch_subscription(void) {
  bool want = s_weather_visible && s_touch_enabled;
  if (want && !s_weather_touch_subscribed) {
    s_weather_touch_down = false;
    s_weather_dragging = false;
    touch_service_subscribe(weather_touch_handler, NULL);
    s_weather_touch_subscribed = true;
  } else if (!want && s_weather_touch_subscribed) {
    touch_service_unsubscribe();
    s_weather_touch_subscribed = false;
    s_weather_touch_down = false;
    s_weather_dragging = false;
  }
}

static void weather_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  window_set_background_color(window, s_theme.bg);

  s_weather_header_layer = layer_create(GRect(0, 0, SCREEN_W, DETAIL_HEADER_H));
  layer_set_update_proc(s_weather_header_layer, weather_header_update_proc);
  layer_add_child(root, s_weather_header_layer);

  s_weather_scroll_layer = scroll_layer_create(GRect(0, DETAIL_HEADER_H, SCREEN_W, DETAIL_VIEW_H));
  scroll_layer_set_shadow_hidden(s_weather_scroll_layer, true);
  scroll_layer_set_callbacks(s_weather_scroll_layer, (ScrollLayerCallbacks) {
    .content_offset_changed_handler = weather_scroll_offset_changed
  });
  scroll_layer_set_click_config_onto_window(s_weather_scroll_layer, window);

  s_weather_content_layer = layer_create(GRect(0, 0, SCREEN_W, DETAIL_VIEW_H));
  layer_set_update_proc(s_weather_content_layer, weather_content_update_proc);
  scroll_layer_add_child(s_weather_scroll_layer, s_weather_content_layer);
  layer_add_child(root, scroll_layer_get_layer(s_weather_scroll_layer));

  s_weather_scrollbar_layer = layer_create(GRect(SCREEN_W - 4, DETAIL_HEADER_H + 2, 3, DETAIL_VIEW_H - 4));
  layer_set_update_proc(s_weather_scrollbar_layer, weather_scrollbar_update_proc);
  layer_add_child(root, s_weather_scrollbar_layer);

  refresh_weather_layout();
  scroll_layer_set_content_offset(s_weather_scroll_layer, GPointZero, false);
}

static void weather_window_appear(Window *window) {
  s_weather_visible = true;
  sync_weather_touch_subscription();
}

static void weather_window_disappear(Window *window) {
  s_weather_visible = false;
  sync_weather_touch_subscription();
}

static void weather_window_unload(Window *window) {
  s_weather_visible = false;
  sync_weather_touch_subscription();
  layer_destroy(s_weather_scrollbar_layer);
  layer_destroy(s_weather_content_layer);
  scroll_layer_destroy(s_weather_scroll_layer);
  layer_destroy(s_weather_header_layer);
  s_weather_scrollbar_layer = NULL;
  s_weather_content_layer = NULL;
  s_weather_scroll_layer = NULL;
  s_weather_header_layer = NULL;
  window_destroy(s_weather_window);
  s_weather_window = NULL;
}

static void open_weather_window(bool haptic) {
  if (s_weather_window) return;

  close_overlay(false);
  if (haptic) {
    trigger_micro_tick(15);
  }

  s_weather_window = window_create();
  window_set_background_color(s_weather_window, s_theme.bg);
  window_set_window_handlers(s_weather_window, (WindowHandlers) {
    .load      = weather_window_load,
    .appear    = weather_window_appear,
    .disappear = weather_window_disappear,
    .unload    = weather_window_unload
  });
  window_stack_push(s_weather_window, true);
}

// ----------------------------------------------------------------------------
// Scrollable Health Dashboard Window (Steps Pace + HR Zone + Sleep & Activity)
// ----------------------------------------------------------------------------
static const char *hr_zone_label(int bpm) {
  if (bpm <= 0)  return "--";
  if (bpm < 60)  return "Rest";
  if (bpm < 95)  return "Normal";
  if (bpm < 125) return "Active";
  return "Cardio";
}

static void health_header_update_proc(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_W, DETAIL_HEADER_H), 0, GCornerNone);

  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_context_set_text_color(ctx, s_theme.cal_header_text);
  graphics_draw_text(ctx, "< HEALTH", f18, GRect(6, 0, 118, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, s_time_buf, f18, GRect(126, 0, 68, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void health_content_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  GFont f28 = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  GFont f24 = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);

  const int right_pad = 6;
  const int card_w = SCREEN_W - PAD_X - right_pad;

  // ---- Card 1: STEPS & DAILY PACE (y = 4..96, 92px tall) ----
  graphics_context_set_fill_color(ctx, s_theme.card_bg);
  graphics_fill_rect(ctx, GRect(PAD_X, 4, card_w, 92), 4, GCornersAll);
  graphics_context_set_fill_color(ctx, s_theme.steps);
  graphics_fill_rect(ctx, GRect(PAD_X, 4, 4, 92), 2, GCornersLeft);

  draw_slot_icon(ctx, SLOT_STEPS, 20, 22);

  char steps_buf[20];
  format_slot_value(SLOT_STEPS, steps_buf, sizeof(steps_buf));
  graphics_context_set_text_color(ctx, s_theme.card_title);
  graphics_draw_text(ctx, steps_buf, f28, GRect(32, 0, 90, 32),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char dist_buf[16];
  format_slot_value(SLOT_DISTANCE, dist_buf, sizeof(dist_buf));
  graphics_context_set_text_color(ctx, s_theme.steps);
  graphics_draw_text(ctx, dist_buf, f24, GRect(118, 4, 72, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Pace Progress Bar (y = 40..50, x = 14..186)
  const int bar_x = 14;
  const int bar_w = 172;
  const int bar_y = 40;
  const int bar_h = 10;
  int goal = (s_steps_typical_day > 0) ? s_steps_typical_day : 10000;
  int steps_cur = (s_steps_count > 0) ? s_steps_count : 0;

  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, GRect(bar_x, bar_y, bar_w, bar_h), 3, GCornersAll);

  int fill_w = (int)(((int32_t)steps_cur * bar_w) / goal);
  if (fill_w > bar_w) fill_w = bar_w;
  if (steps_cur > 0 && fill_w < 4) fill_w = 4;
  if (fill_w > 0) {
    graphics_context_set_fill_color(ctx, s_theme.steps);
    graphics_fill_rect(ctx, GRect(bar_x, bar_y, fill_w, bar_h), 3, GCornersAll);
  }

  // Typical-by-now vertical pace marker tick
  if (s_steps_typical_now > 0) {
    int pace_x = bar_x + (int)(((int32_t)s_steps_typical_now * bar_w) / goal);
    if (pace_x > bar_x + bar_w - 3) pace_x = bar_x + bar_w - 3;
    if (pace_x < bar_x) pace_x = bar_x;
    graphics_context_set_fill_color(ctx, s_theme.sun);
    graphics_fill_rect(ctx, GRect(pace_x, bar_y - 3, 3, bar_h + 6), 1, GCornersAll);
  }

  // Pace readout & goal percentage
  int pct = (goal > 0) ? (int)(((int32_t)steps_cur * 100) / goal) : 0;
  char pct_buf[12];
  snprintf(pct_buf, sizeof(pct_buf), "%d%%", pct);

  if (s_steps_typical_now > 0 && s_steps_count >= 0) {
    int delta = s_steps_count - s_steps_typical_now;
    char delta_buf[24];
    char num_tmp[16];
    if (delta >= 0) {
      format_comma_int(delta, num_tmp, sizeof(num_tmp));
      snprintf(delta_buf, sizeof(delta_buf), "+%s avg", num_tmp);
      graphics_context_set_text_color(ctx, s_theme.steps);
    } else {
      format_comma_int(-delta, num_tmp, sizeof(num_tmp));
      snprintf(delta_buf, sizeof(delta_buf), "-%s avg", num_tmp);
      graphics_context_set_text_color(ctx, s_theme.sun);
    }
    graphics_draw_text(ctx, delta_buf, f24, GRect(14, 56, 126, 28),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, pct_buf, f18, GRect(138, 62, 52, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  } else {
    char goal_buf[24];
    char num_tmp[16];
    format_comma_int(goal, num_tmp, sizeof(num_tmp));
    snprintf(goal_buf, sizeof(goal_buf), "Goal %s", num_tmp);
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, goal_buf, f18, GRect(14, 62, 122, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_context_set_text_color(ctx, s_theme.steps);
    graphics_draw_text(ctx, pct_buf, f24, GRect(132, 56, 58, 28),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }

  // ---- Card 2: HEART RATE & ZONE (y = 102..194, 92px tall) ----
  graphics_context_set_fill_color(ctx, s_theme.card_bg);
  graphics_fill_rect(ctx, GRect(PAD_X, 102, card_w, 92), 4, GCornersAll);
  graphics_context_set_fill_color(ctx, s_theme.hr);
  graphics_fill_rect(ctx, GRect(PAD_X, 102, 4, 92), 2, GCornersLeft);

  draw_slot_icon(ctx, SLOT_HR, 20, 120);

  char hr_buf[16];
  format_slot_value(SLOT_HR, hr_buf, sizeof(hr_buf));
  graphics_context_set_text_color(ctx, s_theme.card_title);
  graphics_draw_text(ctx, hr_buf, f28, GRect(32, 98, 66, 32),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, s_theme.hr);
  graphics_draw_text(ctx, hr_zone_label(s_hr_bpm), f24, GRect(96, 102, 94, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // HR Range Bar (45..165 BPM scale, y = 139..149)
  const int hr_bar_y = 139;
  const int hr_scale_min = 45;
  const int hr_scale_max = 165;
  const int hr_scale_span = hr_scale_max - hr_scale_min;

  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, GRect(bar_x, hr_bar_y, bar_w, bar_h), 3, GCornersAll);

  // Zone ticks at 60, 95, 125 BPM
  static const int zone_ticks[3] = { 60, 95, 125 };
  graphics_context_set_fill_color(ctx, s_theme.divider);
  for (int t = 0; t < 3; t++) {
    int tx = bar_x + ((zone_ticks[t] - hr_scale_min) * bar_w) / hr_scale_span;
    graphics_fill_rect(ctx, GRect(tx, hr_bar_y, 1, bar_h), 0, GCornerNone);
  }

  // Today's Min..Max band
  if (s_hr_today_min > 0 && s_hr_today_max >= s_hr_today_min) {
    int lo = s_hr_today_min < hr_scale_min ? hr_scale_min : (s_hr_today_min > hr_scale_max ? hr_scale_max : s_hr_today_min);
    int hi = s_hr_today_max < hr_scale_min ? hr_scale_min : (s_hr_today_max > hr_scale_max ? hr_scale_max : s_hr_today_max);
    int x1 = bar_x + ((lo - hr_scale_min) * bar_w) / hr_scale_span;
    int x2 = bar_x + ((hi - hr_scale_min) * bar_w) / hr_scale_span;
    int span_w = x2 - x1;
    if (span_w < 6) span_w = 6;
    if (x1 + span_w > bar_x + bar_w) x1 = bar_x + bar_w - span_w;
    graphics_context_set_fill_color(ctx, s_theme.hr);
    graphics_fill_rect(ctx, GRect(x1, hr_bar_y, span_w, bar_h), 3, GCornersAll);
  }

  // Live BPM marker pill
  if (s_hr_bpm > 0) {
    int cur = s_hr_bpm < hr_scale_min ? hr_scale_min : (s_hr_bpm > hr_scale_max ? hr_scale_max : s_hr_bpm);
    int px = bar_x + ((cur - hr_scale_min) * bar_w) / hr_scale_span - 3;
    if (px < bar_x) px = bar_x;
    if (px > bar_x + bar_w - 6) px = bar_x + bar_w - 6;
    graphics_context_set_fill_color(ctx, s_theme.card_title);
    graphics_fill_rect(ctx, GRect(px, hr_bar_y - 2, 6, bar_h + 4), 2, GCornersAll);
  }

  // HR Bottom Row: Lo / Avg / Hi (or clean fallback)
  if (s_hr_today_min > 0 && s_hr_today_max > 0) {
    char b_lo[16], b_avg[16], b_hi[16];
    snprintf(b_lo, sizeof(b_lo), "Lo %d", s_hr_today_min);
    snprintf(b_hi, sizeof(b_hi), "Hi %d", s_hr_today_max);
    graphics_context_set_text_color(ctx, s_theme.weather);
    graphics_draw_text(ctx, b_lo, f18, GRect(14, 158, 58, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    if (s_hr_today_avg > 0) {
      snprintf(b_avg, sizeof(b_avg), "Avg %d", s_hr_today_avg);
      graphics_context_set_text_color(ctx, s_theme.card_title);
      graphics_draw_text(ctx, b_avg, f18, GRect(68, 158, 64, 22),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    }
    graphics_context_set_text_color(ctx, s_theme.hr);
    graphics_draw_text(ctx, b_hi, f18, GRect(132, 158, 58, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  } else if (s_hr_bpm > 0) {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "Live BPM", f18, GRect(14, 158, 96, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_draw_text(ctx, "45-165", f18, GRect(110, 158, 80, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "Wear watch for HR", f18, GRect(14, 158, 174, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  // ---- Below the Fold: SLEEP, ACTIVE, CALORIES (y = 200..338) ----
  // Sleep (y = 200..250)
  draw_slot_icon(ctx, SLOT_SLEEP, 16, 217);
  graphics_context_set_text_color(ctx, s_theme.weather);
  graphics_draw_text(ctx, "SLEEP", f18, GRect(30, 206, 66, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char sleep_buf[16];
  format_slot_value(SLOT_SLEEP, sleep_buf, sizeof(sleep_buf));
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, sleep_buf, f24, GRect(96, 201, 96, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  char deep_buf[28];
  if (s_sleep_deep_minutes > 0) {
    snprintf(deep_buf, sizeof(deep_buf), "Deep %dh %02dm",
             s_sleep_deep_minutes / 60, s_sleep_deep_minutes % 60);
  } else {
    snprintf(deep_buf, sizeof(deep_buf), "Last night");
  }
  graphics_context_set_text_color(ctx, s_theme.text_muted);
  graphics_draw_text(ctx, deep_buf, f18, GRect(30, 228, 162, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Active Minutes (y = 254..294)
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(PAD_X, 254), GPoint(SCREEN_W - right_pad, 254));

  draw_slot_icon(ctx, SLOT_ACTIVE, 16, 274);
  graphics_context_set_text_color(ctx, s_theme.sun);
  graphics_draw_text(ctx, "ACTIVE", f18, GRect(30, 263, 74, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char active_buf[16];
  if (s_active_minutes >= 0) {
    snprintf(active_buf, sizeof(active_buf), "%d min", s_active_minutes);
  } else {
    snprintf(active_buf, sizeof(active_buf), "--");
  }
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, active_buf, f24, GRect(102, 258, 90, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);

  // Calories (y = 296..336)
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_draw_line(ctx, GPoint(PAD_X, 296), GPoint(SCREEN_W - right_pad, 296));

  draw_slot_icon(ctx, SLOT_CALORIES, 16, 316);
  graphics_context_set_text_color(ctx, s_theme.hr);
  graphics_draw_text(ctx, "KCAL", f18, GRect(30, 305, 66, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char kcal_buf[16];
  format_slot_value(SLOT_CALORIES, kcal_buf, sizeof(kcal_buf));
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, kcal_buf, f24, GRect(94, 300, 98, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void health_scrollbar_update_proc(Layer *layer, GContext *ctx) {
  if (!s_health_scroll_layer || s_health_content_h <= DETAIL_VIEW_H) return;

  GRect bounds = layer_get_bounds(layer);
  int track_h = bounds.size.h;
  int max_scroll = s_health_content_h - DETAIL_VIEW_H;
  GPoint offset = scroll_layer_get_content_offset(s_health_scroll_layer);
  int scrolled = -offset.y;
  if (scrolled < 0) scrolled = 0;
  if (scrolled > max_scroll) scrolled = max_scroll;

  int thumb_h = (DETAIL_VIEW_H * track_h) / s_health_content_h;
  if (thumb_h < 22) thumb_h = 22;
  if (thumb_h > track_h) thumb_h = track_h;

  int thumb_y = (max_scroll > 0) ? ((scrolled * (track_h - thumb_h)) / max_scroll) : 0;

  graphics_context_set_fill_color(ctx, s_theme.divider);
  graphics_fill_rect(ctx, GRect(1, 0, 1, track_h), 0, GCornerNone);

  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, thumb_y, 3, thumb_h), 1, GCornersAll);
}

static void health_scroll_offset_changed(ScrollLayer *scroll_layer, void *context) {
  if (s_health_scrollbar_layer) {
    layer_mark_dirty(s_health_scrollbar_layer);
  }
}

static void refresh_health_layout(void) {
  if (!s_health_scroll_layer || !s_health_content_layer) return;

  layer_set_frame(s_health_content_layer, GRect(0, 0, SCREEN_W, s_health_content_h));
  scroll_layer_set_content_size(s_health_scroll_layer, GSize(SCREEN_W, s_health_content_h));
  layer_mark_dirty(s_health_content_layer);
  if (s_health_header_layer) layer_mark_dirty(s_health_header_layer);
  if (s_health_scrollbar_layer) layer_mark_dirty(s_health_scrollbar_layer);
}

static void health_touch_handler(const TouchEvent *event, void *context) {
  if (!event || !s_touch_enabled) return;

  if (event->type == TouchEvent_Touchdown) {
    s_health_touch_down = true;
    s_health_dragging = false;
    s_health_touch_start_x = event->x;
    s_health_touch_start_y = event->y;
    s_health_touch_last_y = event->y;
    return;
  }

  if (event->type == TouchEvent_PositionUpdate) {
    if (!s_health_touch_down) return;
    int step_dy = (int)event->y - (int)s_health_touch_last_y;
    s_health_touch_last_y = event->y;

    int total_dy = (int)event->y - (int)s_health_touch_start_y;
    if (total_dy < 0) total_dy = -total_dy;
    if (total_dy > 6) {
      s_health_dragging = true;
    }

    if (s_health_dragging && s_health_scroll_layer && s_health_content_h > DETAIL_VIEW_H) {
      GPoint off = scroll_layer_get_content_offset(s_health_scroll_layer);
      int min_y = -(s_health_content_h - DETAIL_VIEW_H);
      int new_y = off.y + step_dy;
      if (new_y > 0) new_y = 0;
      if (new_y < min_y) new_y = min_y;
      scroll_layer_set_content_offset(s_health_scroll_layer, GPoint(0, new_y), false);
      if (s_health_scrollbar_layer) {
        layer_mark_dirty(s_health_scrollbar_layer);
      }
    }
    return;
  }

  if (event->type != TouchEvent_Liftoff || !s_health_touch_down) {
    return;
  }
  s_health_touch_down = false;

  if (s_health_dragging) {
    s_health_dragging = false;
    return;
  }

  int dx = (int)event->x - (int)s_health_touch_start_x;
  int dy = (int)event->y - (int)s_health_touch_start_y;
  int abs_dy = dy < 0 ? -dy : dy;

  // Tap "< HEALTH" header or swipe right -> return to clock
  if (event->y <= 28 || (dx >= SWIPE_MIN_PX && dx > abs_dy)) {
    trigger_micro_tick(10);
    window_stack_pop(true);
    return;
  }

  // Swipe left -> switch straight to Agenda overlay
  if (dx <= -SWIPE_MIN_PX && (-dx) > abs_dy) {
    window_stack_pop(false);
    open_overlay(OVERLAY_AGENDA, true);
  }
}

static void sync_health_touch_subscription(void) {
  bool want = s_health_visible && s_touch_enabled;
  if (want && !s_health_touch_subscribed) {
    s_health_touch_down = false;
    s_health_dragging = false;
    touch_service_subscribe(health_touch_handler, NULL);
    s_health_touch_subscribed = true;
  } else if (!want && s_health_touch_subscribed) {
    touch_service_unsubscribe();
    s_health_touch_subscribed = false;
    s_health_touch_down = false;
    s_health_dragging = false;
  }
}

static void health_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  window_set_background_color(window, s_theme.bg);

  s_health_header_layer = layer_create(GRect(0, 0, SCREEN_W, DETAIL_HEADER_H));
  layer_set_update_proc(s_health_header_layer, health_header_update_proc);
  layer_add_child(root, s_health_header_layer);

  s_health_scroll_layer = scroll_layer_create(GRect(0, DETAIL_HEADER_H, SCREEN_W, DETAIL_VIEW_H));
  scroll_layer_set_shadow_hidden(s_health_scroll_layer, true);
  scroll_layer_set_callbacks(s_health_scroll_layer, (ScrollLayerCallbacks) {
    .content_offset_changed_handler = health_scroll_offset_changed
  });
  scroll_layer_set_click_config_onto_window(s_health_scroll_layer, window);

  s_health_content_layer = layer_create(GRect(0, 0, SCREEN_W, s_health_content_h));
  layer_set_update_proc(s_health_content_layer, health_content_update_proc);
  scroll_layer_add_child(s_health_scroll_layer, s_health_content_layer);
  layer_add_child(root, scroll_layer_get_layer(s_health_scroll_layer));

  s_health_scrollbar_layer = layer_create(GRect(SCREEN_W - 4, DETAIL_HEADER_H + 2, 3, DETAIL_VIEW_H - 4));
  layer_set_update_proc(s_health_scrollbar_layer, health_scrollbar_update_proc);
  layer_add_child(root, s_health_scrollbar_layer);

  refresh_health_layout();
  scroll_layer_set_content_offset(s_health_scroll_layer, GPointZero, false);
}

static void health_window_appear(Window *window) {
  s_health_visible = true;
  sync_health_touch_subscription();
}

static void health_window_disappear(Window *window) {
  s_health_visible = false;
  sync_health_touch_subscription();
}

static void health_window_unload(Window *window) {
  s_health_visible = false;
  sync_health_touch_subscription();
  layer_destroy(s_health_scrollbar_layer);
  layer_destroy(s_health_content_layer);
  scroll_layer_destroy(s_health_scroll_layer);
  layer_destroy(s_health_header_layer);
  s_health_scrollbar_layer = NULL;
  s_health_content_layer = NULL;
  s_health_scroll_layer = NULL;
  s_health_header_layer = NULL;
  window_destroy(s_health_window);
  s_health_window = NULL;
}

static void open_health_window(bool haptic) {
  if (s_health_window) return;

  close_overlay(false);
  load_health_summary();
  if (haptic) {
    trigger_micro_tick(15);
  }

  s_health_window = window_create();
  window_set_background_color(s_health_window, s_theme.bg);
  window_set_window_handlers(s_health_window, (WindowHandlers) {
    .load      = health_window_load,
    .appear    = health_window_appear,
    .disappear = health_window_disappear,
    .unload    = health_window_unload
  });
  window_stack_push(s_health_window, true);
}

static void draw_agenda_overlay(GContext *ctx) {
  draw_overlay_header(ctx, "AGENDA");

  GFont f24 = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f14 = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);

  bool has_ev1 = (strcmp(s_cal_time_buf, "CLEAR") != 0 &&
                  strcmp(s_cal_time_buf, "CALENDAR") != 0 &&
                  strcmp(s_cal_time_buf, "CALENDAR PERM") != 0);

  graphics_context_set_fill_color(ctx, s_theme.card_bg);
  graphics_fill_rect(ctx, GRect(PAD_X, 29, SCREEN_W - PAD_X * 2, 95), 4, GCornersAll);
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(PAD_X, 29, 4, 95), 2, GCornersLeft);

  const char *time_hdr = (s_cal_range_buf[0] != '\0') ? s_cal_range_buf : s_cal_time_buf;
  graphics_context_set_text_color(ctx, s_theme.sun);
  graphics_draw_text(ctx, time_hdr, f18, GRect(PAD_X + 10, 31, SCREEN_W - PAD_X * 2 - 26, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  if (has_ev1) {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, ">", f18, GRect(SCREEN_W - PAD_X - 18, 31, 14, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }

  int title_h = (s_cal_loc_buf[0] != '\0') ? 48 : 66;
  graphics_context_set_text_color(ctx, s_theme.card_title);
  graphics_draw_text(ctx, s_cal_title_buf, f24, GRect(PAD_X + 10, 52, SCREEN_W - PAD_X * 2 - 14, title_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  if (s_cal_loc_buf[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.weather);
    graphics_draw_text(ctx, s_cal_loc_buf, f18, GRect(PAD_X + 10, 100, SCREEN_W - PAD_X * 2 - 14, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }

  if (s_cal2_title_buf[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.sun);
    graphics_draw_text(ctx, s_cal2_time_buf, f14, GRect(PAD_X + 4, 130, SCREEN_W - PAD_X * 2 - 22, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, ">", f18, GRect(SCREEN_W - PAD_X - 16, 138, 14, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, s_cal2_title_buf, f18, GRect(PAD_X + 4, 146, SCREEN_W - PAD_X * 2 - 20, 22),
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
    graphics_draw_text(ctx, s_cal3_time_buf, f14, GRect(PAD_X + 4, 179, SCREEN_W - PAD_X * 2 - 22, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, ">", f18, GRect(SCREEN_W - PAD_X - 16, 187, 14, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, s_cal3_title_buf, f18, GRect(PAD_X + 4, 195, SCREEN_W - PAD_X * 2 - 20, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }
}

static void overlay_update_proc(Layer *layer, GContext *ctx) {
  if (s_active_overlay == OVERLAY_NONE) return;

  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  switch (s_active_overlay) {
    case OVERLAY_AGENDA:
      draw_agenda_overlay(ctx);
      break;
    default:
      break;
  }
}

// ----------------------------------------------------------------------------
// Overlay lifecycle, Native Touchscreen, & Hardware Buttons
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
  if (type == OVERLAY_WEATHER) {
    open_weather_window(haptic);
    return;
  }
  if (type == OVERLAY_HEALTH) {
    open_health_window(haptic);
    return;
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

static void cycle_overlay(int delta) {
  // Cycle order: Agenda (3) -> Weather (1) -> Health (2)
  static const OverlayType order[3] = { OVERLAY_AGENDA, OVERLAY_WEATHER, OVERLAY_HEALTH };
  int idx = 0;
  for (int i = 0; i < 3; i++) {
    if (order[i] == s_active_overlay) {
      idx = i;
      break;
    }
  }
  int next = (idx + delta + 3) % 3;
  open_overlay(order[next], true);
}

static void touch_handler(const TouchEvent *event, void *context) {
  if (!event || !s_touch_enabled) return;

  if (event->type == TouchEvent_Touchdown) {
    s_touch_down = true;
    s_touch_down_x = event->x;
    s_touch_down_y = event->y;
    return;
  }

  if (event->type != TouchEvent_Liftoff || !s_touch_down) {
    return;
  }
  s_touch_down = false;

  int dx = (int)event->x - (int)s_touch_down_x;
  int dy = (int)event->y - (int)s_touch_down_y;
  int abs_dx = dx < 0 ? -dx : dx;
  int abs_dy = dy < 0 ? -dy : dy;

  // Horizontal swipe while viewing an overlay switches between Agenda / Weather / Health
  if (s_active_overlay != OVERLAY_NONE && abs_dx >= SWIPE_MIN_PX && abs_dx > abs_dy) {
    cycle_overlay(dx < 0 ? 1 : -1);
    return;
  }

  // Ignore long drags
  if (abs_dx > TAP_MAX_DRAG_PX || abs_dy > TAP_MAX_DRAG_PX) {
    return;
  }

  // Tap while overlay is open
  int tx = (int)event->x;
  int ty = (int)event->y;

  if (s_active_overlay == OVERLAY_AGENDA) {
    if (ty <= 26) {
      close_overlay(true);
      return;
    }
    bool has_ev1 = (strcmp(s_cal_time_buf, "CLEAR") != 0 &&
                    strcmp(s_cal_time_buf, "CALENDAR") != 0 &&
                    strcmp(s_cal_time_buf, "CALENDAR PERM") != 0);
    if (ty <= 126) {
      if (has_ev1) {
        open_event_detail(0);
      } else {
        close_overlay(true);
      }
      return;
    }
    if (ty <= 175) {
      if (s_cal2_title_buf[0] != '\0') {
        open_event_detail(1);
      } else {
        close_overlay(true);
      }
      return;
    }
    if (s_cal3_title_buf[0] != '\0') {
      open_event_detail(2);
    } else {
      close_overlay(true);
    }
    return;
  }

  if (s_active_overlay != OVERLAY_NONE) {
    close_overlay(true);
    return;
  }

  // Main clock tap zones (clock & top bar y < 80 stay neutral to prevent accidental opens)
  if (ty >= 166) {
    open_overlay(OVERLAY_AGENDA, true);
  } else if (ty >= 80 && ty < 140 && tx < 100) {
    open_overlay(OVERLAY_WEATHER, true);
  } else if (ty >= 80 && ty < 166) {
    open_overlay(OVERLAY_HEALTH, true);
  }
}

// ----------------------------------------------------------------------------
// Scrollable Single-Event Detail Window
// ----------------------------------------------------------------------------
static const char *detail_get_title(int idx) {
  if (idx >= 0 && idx < AGENDA_MAX_EVENTS && s_event_details[idx].loaded &&
      s_event_details[idx].title[0] != '\0') {
    return s_event_details[idx].title;
  }
  if (idx == 0) return s_cal_title_buf;
  if (idx == 1) return s_cal2_title_buf;
  if (idx == 2) return s_cal3_title_buf;
  return "";
}

static const char *detail_get_when(int idx) {
  if (idx >= 0 && idx < AGENDA_MAX_EVENTS && s_event_details[idx].loaded &&
      s_event_details[idx].when[0] != '\0') {
    return s_event_details[idx].when;
  }
  if (idx == 0) return (s_cal_range_buf[0] != '\0') ? s_cal_range_buf : s_cal_time_buf;
  if (idx == 1) return s_cal2_time_buf;
  if (idx == 2) return s_cal3_time_buf;
  return "";
}

static const char *detail_get_location(int idx) {
  if (idx >= 0 && idx < AGENDA_MAX_EVENTS && s_event_details[idx].loaded) {
    return s_event_details[idx].location;
  }
  if (idx == 0) return s_cal_loc_buf;
  return "";
}

static const char *detail_get_calendar(int idx) {
  if (idx >= 0 && idx < AGENDA_MAX_EVENTS && s_event_details[idx].loaded) {
    return s_event_details[idx].calendar;
  }
  return "";
}

static const char *detail_get_desc(int idx) {
  if (idx >= 0 && idx < AGENDA_MAX_EVENTS && s_event_details[idx].loaded) {
    return s_event_details[idx].desc;
  }
  return "Loading details...";
}

static int measure_block_h(const char *text, GFont font, int width) {
  if (!text || text[0] == '\0') return 0;
  GSize sz = graphics_text_layout_get_content_size(
      text, font, GRect(0, 0, width, 1200),
      GTextOverflowModeWordWrap, GTextAlignmentLeft);
  return sz.h + 4;
}

static int compute_detail_content_height(int idx) {
  const int text_w = SCREEN_W - 18;
  GFont f24 = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18b = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18);

  int y = 6;
  y += measure_block_h(detail_get_title(idx), f24, text_w) + 6;
  y += measure_block_h(detail_get_when(idx), f18b, text_w) + 10;
  y += 8; // divider spacing

  const char *loc = detail_get_location(idx);
  if (loc[0] != '\0') {
    y += 16 + measure_block_h(loc, f18b, text_w) + 8;
  }

  const char *cal = detail_get_calendar(idx);
  if (cal[0] != '\0') {
    y += 16 + measure_block_h(cal, f18, text_w) + 8;
  }

  const char *desc = detail_get_desc(idx);
  if (desc[0] != '\0') {
    y += 8 + 16 + measure_block_h(desc, f18, text_w) + 10;
  } else {
    y += 8 + 22;
  }

  y += 16;
  if (y < DETAIL_VIEW_H) y = DETAIL_VIEW_H;
  return y;
}

static void detail_header_update_proc(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_W, DETAIL_HEADER_H), 0, GCornerNone);

  GFont f18 = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  graphics_context_set_text_color(ctx, s_theme.cal_header_text);
  graphics_draw_text(ctx, "< AGENDA", f18, GRect(6, 0, 112, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, s_time_buf, f18, GRect(120, 0, 74, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void detail_content_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, s_theme.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  const int x = 7;
  const int text_w = SCREEN_W - 18;
  GFont f24  = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f18b = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f18  = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  GFont f14b = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);

  int idx = s_detail_index;
  int y = 6;

  // Title
  const char *title = detail_get_title(idx);
  int h = measure_block_h(title, f24, text_w);
  graphics_context_set_text_color(ctx, s_theme.text_main);
  graphics_draw_text(ctx, title, f24, GRect(x, y, text_w, h + 4),
                     GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  y += h + 6;

  // Date & Time Range
  const char *when = detail_get_when(idx);
  h = measure_block_h(when, f18b, text_w);
  graphics_context_set_text_color(ctx, s_theme.sun);
  graphics_draw_text(ctx, when, f18b, GRect(x, y, text_w, h + 4),
                     GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  y += h + 10;

  // Divider
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(x, y), GPoint(SCREEN_W - 11, y));
  y += 8;

  // Location
  const char *loc = detail_get_location(idx);
  if (loc[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.weather);
    graphics_draw_text(ctx, "LOCATION", f14b, GRect(x, y, text_w, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    y += 16;
    h = measure_block_h(loc, f18b, text_w);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, loc, f18b, GRect(x, y, text_w, h + 4),
                       GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
    y += h + 8;
  }

  // Calendar
  const char *cal = detail_get_calendar(idx);
  if (cal[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.steps);
    graphics_draw_text(ctx, "CALENDAR", f14b, GRect(x, y, text_w, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    y += 16;
    h = measure_block_h(cal, f18, text_w);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, cal, f18, GRect(x, y, text_w, h + 4),
                       GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
    y += h + 8;
  }

  // Notes / Description
  graphics_context_set_stroke_color(ctx, s_theme.divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(x, y), GPoint(SCREEN_W - 11, y));
  y += 8;

  const char *desc = detail_get_desc(idx);
  if (desc[0] != '\0') {
    graphics_context_set_text_color(ctx, s_theme.weather);
    graphics_draw_text(ctx, "NOTES", f14b, GRect(x, y, text_w, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    y += 16;
    h = measure_block_h(desc, f18, text_w);
    graphics_context_set_text_color(ctx, s_theme.text_main);
    graphics_draw_text(ctx, desc, f18, GRect(x, y, text_w, h + 4),
                       GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  } else {
    graphics_context_set_text_color(ctx, s_theme.text_muted);
    graphics_draw_text(ctx, "No additional notes", f18, GRect(x, y, text_w, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }
}

static void detail_scrollbar_update_proc(Layer *layer, GContext *ctx) {
  if (!s_detail_scroll_layer || s_detail_content_h <= DETAIL_VIEW_H) return;

  GRect bounds = layer_get_bounds(layer);
  int track_h = bounds.size.h;
  int max_scroll = s_detail_content_h - DETAIL_VIEW_H;
  GPoint offset = scroll_layer_get_content_offset(s_detail_scroll_layer);
  int scrolled = -offset.y;
  if (scrolled < 0) scrolled = 0;
  if (scrolled > max_scroll) scrolled = max_scroll;

  int thumb_h = (DETAIL_VIEW_H * track_h) / s_detail_content_h;
  if (thumb_h < 22) thumb_h = 22;
  if (thumb_h > track_h) thumb_h = track_h;

  int thumb_y = (max_scroll > 0) ? ((scrolled * (track_h - thumb_h)) / max_scroll) : 0;

  graphics_context_set_fill_color(ctx, s_theme.divider);
  graphics_fill_rect(ctx, GRect(1, 0, 1, track_h), 0, GCornerNone);

  graphics_context_set_fill_color(ctx, s_theme.cal_accent);
  graphics_fill_rect(ctx, GRect(0, thumb_y, 3, thumb_h), 1, GCornersAll);
}

static void detail_scroll_offset_changed(ScrollLayer *scroll_layer, void *context) {
  if (s_detail_scrollbar_layer) {
    layer_mark_dirty(s_detail_scrollbar_layer);
  }
}

static void refresh_detail_layout(void) {
  if (!s_detail_scroll_layer || !s_detail_content_layer) return;

  s_detail_content_h = compute_detail_content_height(s_detail_index);
  layer_set_frame(s_detail_content_layer, GRect(0, 0, SCREEN_W, s_detail_content_h));
  scroll_layer_set_content_size(s_detail_scroll_layer, GSize(SCREEN_W, s_detail_content_h));
  layer_mark_dirty(s_detail_content_layer);
  if (s_detail_header_layer) layer_mark_dirty(s_detail_header_layer);
  if (s_detail_scrollbar_layer) layer_mark_dirty(s_detail_scrollbar_layer);
}

static void detail_touch_handler(const TouchEvent *event, void *context) {
  if (!event || !s_touch_enabled) return;

  if (event->type == TouchEvent_Touchdown) {
    s_detail_touch_down = true;
    s_detail_dragging = false;
    s_detail_touch_start_x = event->x;
    s_detail_touch_start_y = event->y;
    s_detail_touch_last_y = event->y;
    return;
  }

  if (event->type == TouchEvent_PositionUpdate) {
    if (!s_detail_touch_down) return;
    int step_dy = (int)event->y - (int)s_detail_touch_last_y;
    s_detail_touch_last_y = event->y;

    int total_dy = (int)event->y - (int)s_detail_touch_start_y;
    if (total_dy < 0) total_dy = -total_dy;
    if (total_dy > 6) {
      s_detail_dragging = true;
    }

    if (s_detail_dragging && s_detail_scroll_layer && s_detail_content_h > DETAIL_VIEW_H) {
      GPoint off = scroll_layer_get_content_offset(s_detail_scroll_layer);
      int min_y = -(s_detail_content_h - DETAIL_VIEW_H);
      int new_y = off.y + step_dy;
      if (new_y > 0) new_y = 0;
      if (new_y < min_y) new_y = min_y;
      scroll_layer_set_content_offset(s_detail_scroll_layer, GPoint(0, new_y), false);
      if (s_detail_scrollbar_layer) {
        layer_mark_dirty(s_detail_scrollbar_layer);
      }
    }
    return;
  }

  if (event->type != TouchEvent_Liftoff || !s_detail_touch_down) {
    return;
  }
  s_detail_touch_down = false;

  if (s_detail_dragging) {
    s_detail_dragging = false;
    return;
  }

  int dx = (int)event->x - (int)s_detail_touch_start_x;
  int dy = (int)event->y - (int)s_detail_touch_start_y;
  int abs_dy = dy < 0 ? -dy : dy;

  // Tap "< AGENDA" header bar or swipe right to return to Agenda
  if (event->y <= 28 || (dx >= SWIPE_MIN_PX && dx > abs_dy)) {
    trigger_micro_tick(10);
    window_stack_pop(true);
  }
}

static void sync_detail_touch_subscription(void) {
  bool want = s_detail_visible && s_touch_enabled;
  if (want && !s_detail_touch_subscribed) {
    s_detail_touch_down = false;
    s_detail_dragging = false;
    touch_service_subscribe(detail_touch_handler, NULL);
    s_detail_touch_subscribed = true;
  } else if (!want && s_detail_touch_subscribed) {
    touch_service_unsubscribe();
    s_detail_touch_subscribed = false;
    s_detail_touch_down = false;
    s_detail_dragging = false;
  }
}

static void detail_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  window_set_background_color(window, s_theme.bg);

  s_detail_header_layer = layer_create(GRect(0, 0, SCREEN_W, DETAIL_HEADER_H));
  layer_set_update_proc(s_detail_header_layer, detail_header_update_proc);
  layer_add_child(root, s_detail_header_layer);

  s_detail_scroll_layer = scroll_layer_create(GRect(0, DETAIL_HEADER_H, SCREEN_W, DETAIL_VIEW_H));
  scroll_layer_set_shadow_hidden(s_detail_scroll_layer, true);
  scroll_layer_set_callbacks(s_detail_scroll_layer, (ScrollLayerCallbacks) {
    .content_offset_changed_handler = detail_scroll_offset_changed
  });
  scroll_layer_set_click_config_onto_window(s_detail_scroll_layer, window);

  s_detail_content_layer = layer_create(GRect(0, 0, SCREEN_W, DETAIL_VIEW_H));
  layer_set_update_proc(s_detail_content_layer, detail_content_update_proc);
  scroll_layer_add_child(s_detail_scroll_layer, s_detail_content_layer);
  layer_add_child(root, scroll_layer_get_layer(s_detail_scroll_layer));

  s_detail_scrollbar_layer = layer_create(GRect(SCREEN_W - 4, DETAIL_HEADER_H + 2, 3, DETAIL_VIEW_H - 4));
  layer_set_update_proc(s_detail_scrollbar_layer, detail_scrollbar_update_proc);
  layer_add_child(root, s_detail_scrollbar_layer);

  refresh_detail_layout();
  scroll_layer_set_content_offset(s_detail_scroll_layer, GPointZero, false);
}

static void detail_window_appear(Window *window) {
  s_detail_visible = true;
  sync_detail_touch_subscription();
}

static void detail_window_disappear(Window *window) {
  s_detail_visible = false;
  sync_detail_touch_subscription();
}

static void detail_window_unload(Window *window) {
  s_detail_visible = false;
  sync_detail_touch_subscription();
  layer_destroy(s_detail_scrollbar_layer);
  layer_destroy(s_detail_content_layer);
  scroll_layer_destroy(s_detail_scroll_layer);
  layer_destroy(s_detail_header_layer);
  s_detail_scrollbar_layer = NULL;
  s_detail_content_layer = NULL;
  s_detail_scroll_layer = NULL;
  s_detail_header_layer = NULL;
  window_destroy(s_detail_window);
  s_detail_window = NULL;
}

static void open_event_detail(int index) {
  if (index < 0 || index >= AGENDA_MAX_EVENTS) return;
  if (s_detail_window) return;

  // Pause main overlay auto-return while reading an appointment
  if (s_overlay_timer) {
    app_timer_cancel(s_overlay_timer);
    s_overlay_timer = NULL;
  }

  s_detail_index = index;
  trigger_micro_tick(15);

  if (!s_event_details[index].loaded) {
    request_event_detail(index);
  }

  s_detail_window = window_create();
  window_set_background_color(s_detail_window, s_theme.bg);
  window_set_window_handlers(s_detail_window, (WindowHandlers) {
    .load      = detail_window_load,
    .appear    = detail_window_appear,
    .disappear = detail_window_disappear,
    .unload    = detail_window_unload
  });
  window_stack_push(s_detail_window, true);
}

static void sync_touch_subscription(void) {
  bool want = s_window_visible && s_touch_enabled;
  if (want && !s_touch_subscribed) {
    s_touch_down = false;
    touch_service_subscribe(touch_handler, NULL);
    s_touch_subscribed = true;
  } else if (!want && s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
    s_touch_down = false;
  }
}

// Physical button shortcuts (always available)
static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_active_overlay == OVERLAY_WEATHER) {
    close_overlay(true);
  } else {
    open_overlay(OVERLAY_WEATHER, true);
  }
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_active_overlay == OVERLAY_AGENDA) {
    bool has_ev1 = (strcmp(s_cal_time_buf, "CLEAR") != 0 &&
                    strcmp(s_cal_time_buf, "CALENDAR") != 0 &&
                    strcmp(s_cal_time_buf, "CALENDAR PERM") != 0);
    if (has_ev1) {
      open_event_detail(0);
    }
    return;
  }
  if (s_active_overlay == OVERLAY_HEALTH) {
    close_overlay(true);
  } else {
    open_overlay(OVERLAY_HEALTH, true);
  }
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_active_overlay == OVERLAY_AGENDA) {
    close_overlay(true);
  } else {
    open_overlay(OVERLAY_AGENDA, true);
  }
}

static void back_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_active_overlay != OVERLAY_NONE) {
    close_overlay(true);
  } else {
    window_stack_pop(true);
  }
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click_handler);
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
  if (s_detail_header_layer) {
    layer_mark_dirty(s_detail_header_layer);
  }
  if (s_weather_header_layer) {
    layer_mark_dirty(s_weather_header_layer);
  }
  if (s_health_header_layer) {
    layer_mark_dirty(s_health_header_layer);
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
    if (s_health_window) {
      load_health_summary();
      refresh_health_layout();
    }
  }
}
#endif

// ----------------------------------------------------------------------------
// AppMessage handlers
// ----------------------------------------------------------------------------
static int clamp_slot(int v, int fallback) {
  return (v >= SLOT_OFF && v <= SLOT_CALORIES) ? v : fallback;
}

static void inbox_received_callback(DictionaryIterator *iter, void *context) {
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

  Tuple *high_t = dict_find(iter, MESSAGE_KEY_WeatherHigh);
  if (high_t) {
    s_weather_high = (int)high_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_HIGH, s_weather_high);
  }

  Tuple *low_t = dict_find(iter, MESSAGE_KEY_WeatherLow);
  if (low_t) {
    s_weather_low = (int)low_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_LOW, s_weather_low);
  }

  Tuple *daily_t = dict_find(iter, MESSAGE_KEY_WeatherDaily);
  if (daily_t && daily_t->type == TUPLE_CSTRING) {
    snprintf(s_daily_raw, sizeof(s_daily_raw), "%s", daily_t->value->cstring);
    parse_daily_forecast(s_daily_raw);
    persist_write_string(PERSIST_KEY_WEATHER_DAILY, s_daily_raw);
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

  Tuple *wdir_t = dict_find(iter, MESSAGE_KEY_WeatherWindDir);
  if (wdir_t) {
    s_weather_wind_dir = (int)wdir_t->value->int32;
    persist_write_int(PERSIST_KEY_WEATHER_WDIR, s_weather_wind_dir);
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
    // Summary updated; refresh cached details when next opened
    for (int i = 0; i < AGENDA_MAX_EVENTS; i++) {
      s_event_details[i].loaded = false;
    }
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

  // Single-Event Detail payload (for scrollable detail view)
  Tuple *det_idx_t = dict_find(iter, MESSAGE_KEY_DetailIndex);
  if (det_idx_t) {
    int idx = (int)det_idx_t->value->int32;
    if (idx >= 0 && idx < AGENDA_MAX_EVENTS) {
      EventDetail *d = &s_event_details[idx];
      d->title[0] = '\0';
      d->when[0] = '\0';
      d->location[0] = '\0';
      d->calendar[0] = '\0';
      d->desc[0] = '\0';

      Tuple *t_title = dict_find(iter, MESSAGE_KEY_DetailTitle);
      if (t_title && t_title->type == TUPLE_CSTRING) {
        snprintf(d->title, sizeof(d->title), "%s", t_title->value->cstring);
      }
      Tuple *t_when = dict_find(iter, MESSAGE_KEY_DetailWhen);
      if (t_when && t_when->type == TUPLE_CSTRING) {
        snprintf(d->when, sizeof(d->when), "%s", t_when->value->cstring);
      }
      Tuple *t_loc = dict_find(iter, MESSAGE_KEY_DetailLocation);
      if (t_loc && t_loc->type == TUPLE_CSTRING) {
        snprintf(d->location, sizeof(d->location), "%s", t_loc->value->cstring);
      }
      Tuple *t_cal = dict_find(iter, MESSAGE_KEY_DetailCalendar);
      if (t_cal && t_cal->type == TUPLE_CSTRING) {
        snprintf(d->calendar, sizeof(d->calendar), "%s", t_cal->value->cstring);
      }
      Tuple *t_desc = dict_find(iter, MESSAGE_KEY_DetailDesc);
      if (t_desc && t_desc->type == TUPLE_CSTRING) {
        snprintf(d->desc, sizeof(d->desc), "%s", t_desc->value->cstring);
      }
      d->loaded = true;

      if (s_detail_window && s_detail_index == idx) {
        refresh_detail_layout();
      }
    }
  }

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
  if (persist_exists(PERSIST_KEY_WEATHER_HIGH)) {
    s_weather_high = (int)persist_read_int(PERSIST_KEY_WEATHER_HIGH);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_LOW)) {
    s_weather_low = (int)persist_read_int(PERSIST_KEY_WEATHER_LOW);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_DAILY)) {
    persist_read_string(PERSIST_KEY_WEATHER_DAILY, s_daily_raw, sizeof(s_daily_raw));
    parse_daily_forecast(s_daily_raw);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_FEELS)) {
    s_weather_feels = (int)persist_read_int(PERSIST_KEY_WEATHER_FEELS);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_WIND)) {
    s_weather_wind = (int)persist_read_int(PERSIST_KEY_WEATHER_WIND);
  }
  if (persist_exists(PERSIST_KEY_WEATHER_WDIR)) {
    s_weather_wind_dir = (int)persist_read_int(PERSIST_KEY_WEATHER_WDIR);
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

  s_date_layer = make_text_layer(
      GRect(PAD_X + 11, 0, 100, 20),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.text_muted, GTextAlignmentLeft, s_date_buf);
  s_battery_layer = make_text_layer(
      GRect(SCREEN_W - PAD_X - 75, 0, 48, 20),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.text_muted, GTextAlignmentRight, s_battery_buf);

  s_time_layer = make_text_layer(
      GRect(0, 15, SCREEN_W, 66),
      FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM, s_theme.text_main, GTextAlignmentCenter, s_time_buf);

  s_temp_layer = make_text_layer(
      GRect(34, 82, 64, 32),
      FONT_KEY_GOTHIC_28_BOLD, s_theme.text_main, GTextAlignmentLeft, s_temp_buf);
  s_cond_layer = make_text_layer(
      GRect(PAD_X, 114, 92, 22),
      FONT_KEY_GOTHIC_18_BOLD, s_theme.weather, GTextAlignmentLeft, s_cond_buf);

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

  s_overlay_layer = layer_create(bounds);
  layer_set_update_proc(s_overlay_layer, overlay_update_proc);
  layer_set_hidden(s_overlay_layer, true);
  layer_add_child(root, s_overlay_layer);

  s_quiet_time = quiet_time_is_active();
  time_t now = time(NULL);
  update_time(localtime(&now));
  battery_handler(battery_state_service_peek());
  s_bt_connected = connection_service_peek_pebble_app_connection();
  update_health_metrics();
}

static void main_window_appear(Window *window) {
  s_window_visible = true;
  sync_touch_subscription();
  if (s_active_overlay != OVERLAY_NONE && !s_overlay_timer) {
    s_overlay_timer = app_timer_register(OVERLAY_TIMEOUT_MS, overlay_timeout_cb, NULL);
  }
}

static void main_window_disappear(Window *window) {
  s_window_visible = false;
  sync_touch_subscription();
}

static void main_window_unload(Window *window) {
  close_overlay(false);
  s_window_visible = false;
  sync_touch_subscription();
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
  window_set_click_config_provider(s_main_window, click_config_provider);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load      = main_window_load,
    .appear    = main_window_appear,
    .disappear = main_window_disappear,
    .unload    = main_window_unload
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

  app_message_register_inbox_received(inbox_received_callback);
  app_message_open(1024, 64);
}

static void deinit(void) {
  close_overlay(false);
  s_window_visible = false;
  sync_touch_subscription();
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
#ifdef PBL_HEALTH
  health_service_events_unsubscribe();
#endif
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
