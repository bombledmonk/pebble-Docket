// ============================================================================
// Docket — PebbleKit JS companion script
//   - Clay phone settings page (@rebble/clay)
//   - Rich Open-Meteo weather (current + Hi/Lo + rain %, GPS or manual city)
//   - Native Phone Calendar plugin (Pebble.subscribeToSource('calendar','event'))
//     so Outlook / Android calendars sync directly with zero .ics URL needed,
//     plus optional .ics URL override in settings.
// ============================================================================

var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var ics = require('./ics');

var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

var STORAGE_KEY = 'pt2_dashboard_phone_settings_v1';
var calendarSub = null;
var latestPluginInstances = null;

function loadPhoneSettings() {
  var defaults = {
    TempUnit: 'F',
    ManualLocation: '',
    CalendarFilter: '',
    CalendarUrl: '',
    Calendar24h: '12'
  };
  try {
    var raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return defaults;
    var parsed = JSON.parse(raw);
    return {
      TempUnit: parsed.TempUnit || defaults.TempUnit,
      ManualLocation: typeof parsed.ManualLocation === 'string' ? parsed.ManualLocation.trim() : '',
      CalendarFilter: typeof parsed.CalendarFilter === 'string' ? parsed.CalendarFilter.trim() : '',
      CalendarUrl: typeof parsed.CalendarUrl === 'string' ? parsed.CalendarUrl.trim() : '',
      Calendar24h: parsed.Calendar24h || defaults.Calendar24h
    };
  } catch (e) {
    return defaults;
  }
}

function savePhoneSettings(settings) {
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
  } catch (e) {
    console.log('Failed to persist phone settings:', e);
  }
}

// Map WMO weather codes from Open-Meteo -> watchface icon enum + short label
function mapWmoWeather(code) {
  if (code === 0) return { icon: 1, label: 'Clear' };
  if (code === 1 || code === 2) return { icon: 2, label: 'Partly' };
  if (code === 3 || code === 45 || code === 48) return { icon: 3, label: 'Cloudy' };
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return { icon: 4, label: 'Rain' };
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return { icon: 6, label: 'Snow' };
  if (code >= 95) return { icon: 5, label: 'Storm' };
  return { icon: 3, label: 'Cloudy' };
}

function sendToWatch(payload) {
  Pebble.sendAppMessage(
    payload,
    function () {
      console.log('AppMessage sent:', JSON.stringify(payload));
    },
    function (err) {
      console.log('AppMessage failed:', JSON.stringify(err));
    }
  );
}

// ----------------------------------------------------------------------------
// Rich Weather via Open-Meteo (no API key required)
// ----------------------------------------------------------------------------
function fetchWeatherForCoords(lat, lon) {
  var settings = loadPhoneSettings();
  var unitParam = settings.TempUnit === 'C' ? 'celsius' : 'fahrenheit';

  var url =
    'https://api.open-meteo.com/v1/forecast?latitude=' +
    encodeURIComponent(lat) +
    '&longitude=' +
    encodeURIComponent(lon) +
    '&current=temperature_2m,weather_code' +
    '&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max' +
    '&forecast_days=1&timezone=auto&temperature_unit=' +
    unitParam;

  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    if (xhr.status !== 200) {
      console.log('Weather HTTP error:', xhr.status);
      return;
    }
    try {
      var data = JSON.parse(xhr.responseText);
      var temp = Math.round(data.current.temperature_2m);
      var mapped = mapWmoWeather(data.current.weather_code);
      var hi = data.daily && data.daily.temperature_2m_max ? Math.round(data.daily.temperature_2m_max[0]) : temp;
      var lo = data.daily && data.daily.temperature_2m_min ? Math.round(data.daily.temperature_2m_min[0]) : temp;
      var precip =
        data.daily && data.daily.precipitation_probability_max
          ? Math.round(data.daily.precipitation_probability_max[0] || 0)
          : 0;

      var subline = precip >= 20 ? (hi + '/' + lo + ' ' + precip + '%') : (hi + '° / ' + lo + '°');

      sendToWatch({
        WeatherTemp: temp,
        WeatherHigh: hi,
        WeatherLow: lo,
        WeatherPrecip: precip,
        WeatherCondition: subline,
        WeatherIcon: mapped.icon
      });
    } catch (e) {
      console.log('Weather parse error:', e);
    }
  };
  xhr.onerror = function () {
    console.log('Weather network error');
  };
  xhr.open('GET', url);
  xhr.send();
}

function fetchWeatherForCity(cityName) {
  var url =
    'https://geocoding-api.open-meteo.com/v1/search?name=' +
    encodeURIComponent(cityName) +
    '&count=1&language=en&format=json';

  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    if (xhr.status !== 200) return;
    try {
      var data = JSON.parse(xhr.responseText);
      if (data.results && data.results.length > 0) {
        fetchWeatherForCoords(data.results[0].latitude, data.results[0].longitude);
      } else {
        console.log('Manual city not found:', cityName);
      }
    } catch (e) {
      console.log('Geocoding parse error:', e);
    }
  };
  xhr.open('GET', url);
  xhr.send();
}

function fetchWeather() {
  var settings = loadPhoneSettings();
  if (settings.ManualLocation) {
    var coordMatch = /^\s*(-?\d+(?:\.\d+)?)\s*,\s*(-?\d+(?:\.\d+)?)\s*$/.exec(settings.ManualLocation);
    if (coordMatch) {
      fetchWeatherForCoords(parseFloat(coordMatch[1]), parseFloat(coordMatch[2]));
    } else {
      fetchWeatherForCity(settings.ManualLocation);
    }
    return;
  }

  navigator.geolocation.getCurrentPosition(
    function (pos) {
      fetchWeatherForCoords(pos.coords.latitude, pos.coords.longitude);
    },
    function (err) {
      console.log('Geolocation error:', err.message);
    },
    { timeout: 15000, maximumAge: 60000 }
  );
}

// ----------------------------------------------------------------------------
// Next Calendar Appointment:
//   1. Native Phone Calendar plugin (Pebble.subscribeToSource('calendar','event'))
//      — reads Android/Outlook calendars synced on the phone directly.
//   2. Optional .ics / JSON URL override if configured in Clay settings.
// ----------------------------------------------------------------------------
function extractTextProp(prop) {
  if (!prop) return '';
  if (prop.longText && prop.longText.text) return prop.longText.text;
  if (prop.shortText && prop.shortText.text) return prop.shortText.text;
  return '';
}

function extractTimestampMs(prop) {
  if (!prop || !prop.timestamp || prop.timestamp.value === undefined || prop.timestamp.value === null) {
    return null;
  }
  var val = Number(prop.timestamp.value);
  if (isNaN(val)) return null;
  // Built-in plugin returns Unix seconds; handle milliseconds defensively too
  return val < 1000000000000 ? val * 1000 : val;
}

function pushNextFromPluginInstances(instances) {
  var settings = loadPhoneSettings();
  var use24h = settings.Calendar24h === '24';
  var filterLower = (settings.CalendarFilter || '').toLowerCase();
  var now = new Date();
  var cutoffStartMs = now.getTime() - 10 * 60 * 1000;

  var candidates = [];
  for (var i = 0; i < (instances || []).length; i++) {
    var props = instances[i].properties || {};
    var title = extractTextProp(props.name) || 'Busy';
    var calName = extractTextProp(props.calendar);
    if (filterLower && calName.toLowerCase().indexOf(filterLower) === -1) {
      continue;
    }

    var allDay = !!(props.all_day && props.all_day.boolean && props.all_day.boolean.value);
    var startMs = extractTimestampMs(props.starts_at);
    var endMs = extractTimestampMs(props.ends_at);
    if (startMs === null) continue;
    if (endMs === null) {
      endMs = startMs + (allDay ? 24 * 60 * 60 * 1000 : 60 * 60 * 1000);
    }

    // Skip events that already ended, or started more than 10m ago (unless all-day today)
    if (endMs <= now.getTime()) continue;
    if (!allDay && startMs < cutoffStartMs) continue;

    candidates.push({
      start: new Date(startMs),
      end: new Date(endMs),
      allDay: allDay,
      title: title
    });
  }

  // Prefer upcoming timed meetings over already-started all-day banners
  candidates.sort(function (a, b) {
    var aAllDayStarted = a.allDay && a.start.getTime() <= now.getTime();
    var bAllDayStarted = b.allDay && b.start.getTime() <= now.getTime();
    if (aAllDayStarted !== bAllDayStarted) {
      return aAllDayStarted ? 1 : -1;
    }
    if (a.start.getTime() !== b.start.getTime()) {
      return a.start.getTime() - b.start.getTime();
    }
    return (a.allDay ? 1 : 0) - (b.allDay ? 1 : 0);
  });

  if (candidates.length > 0) {
    var nextEvt = candidates[0];
    sendToWatch({
      CalendarTime: ics.formatEventTimeLabel(nextEvt, now, use24h),
      CalendarTitle: nextEvt.title.slice(0, 44)
    });
  } else {
    sendToWatch({
      CalendarTime: 'CLEAR',
      CalendarTitle: 'No upcoming events'
    });
  }
}

function stopPhoneCalendarSubscription() {
  if (calendarSub && typeof calendarSub.unsubscribe === 'function') {
    try {
      calendarSub.unsubscribe();
    } catch (e) {
      console.log('Calendar unsubscribe error:', e);
    }
  }
  calendarSub = null;
}

function startPhoneCalendarSubscription() {
  if (typeof Pebble.subscribeToSource !== 'function') {
    console.log('Pebble.subscribeToSource not available in this mobile app');
    sendToWatch({
      CalendarTime: 'CALENDAR',
      CalendarTitle: 'Add .ics in settings'
    });
    return;
  }

  stopPhoneCalendarSubscription();

  try {
    calendarSub = Pebble.subscribeToSource({
      category: 'calendar',
      item: 'event',
      properties: ['name', 'location', 'starts_at', 'ends_at', 'all_day', 'calendar'],
      onData: function (envelope) {
        console.log('Phone calendar update received:', envelope && envelope.instances ? envelope.instances.length : 0, 'events');
        latestPluginInstances = (envelope && envelope.instances) ? envelope.instances : [];
        // Only push if user hasn't switched to a custom .ics URL override
        if (!loadPhoneSettings().CalendarUrl) {
          pushNextFromPluginInstances(latestPluginInstances);
        }
      },
      onError: function (err) {
        console.log('Phone calendar plugin error:', JSON.stringify(err));
        sendToWatch({
          CalendarTime: 'CALENDAR PERM',
          CalendarTitle: 'Allow Calendar in app'
        });
      }
    });
  } catch (e) {
    console.log('Failed to subscribe to phone calendar:', e);
  }
}

function fetchCalendarFromUrl(url, use24h) {
  if (url.indexOf('webcal://') === 0) {
    url = 'https://' + url.slice('webcal://'.length);
  }

  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    if (xhr.status !== 200) {
      console.log('Calendar HTTP error:', xhr.status);
      sendToWatch({
        CalendarTime: 'CALENDAR ERR',
        CalendarTitle: 'HTTP ' + xhr.status
      });
      return;
    }

    var body = xhr.responseText || '';
    var trimmed = body.trim();

    if (trimmed.charAt(0) === '{') {
      try {
        var jsonEvt = JSON.parse(trimmed);
        sendToWatch({
          CalendarTime: jsonEvt.timeLabel || 'UPCOMING',
          CalendarTitle: jsonEvt.title || 'Untitled event'
        });
      } catch (e) {
        console.log('Calendar JSON parse error:', e);
      }
      return;
    }

    var now = new Date();
    var nextEvt = ics.findNextEvent(body, now);
    if (nextEvt) {
      sendToWatch({
        CalendarTime: ics.formatEventTimeLabel(nextEvt, now, use24h),
        CalendarTitle: nextEvt.title.slice(0, 44)
      });
    } else {
      sendToWatch({
        CalendarTime: 'CLEAR WEEK',
        CalendarTitle: 'No upcoming events'
      });
    }
  };
  xhr.onerror = function () {
    console.log('Calendar network error');
  };
  xhr.open('GET', url);
  xhr.send();
}

function fetchNextAppointment() {
  var settings = loadPhoneSettings();
  var use24h = settings.Calendar24h === '24';

  if (settings.CalendarUrl) {
    stopPhoneCalendarSubscription();
    fetchCalendarFromUrl(settings.CalendarUrl, use24h);
    return;
  }

  // Native phone calendar plugin (Outlook / Google / Android CalendarProvider)
  if (!calendarSub) {
    startPhoneCalendarSubscription();
  } else if (latestPluginInstances !== null) {
    // Re-evaluate countdown labels ("IN 25M") with current clock
    pushNextFromPluginInstances(latestPluginInstances);
  }
}

function refreshAll() {
  fetchWeather();
  fetchNextAppointment();
}

// ----------------------------------------------------------------------------
// Clay settings events
// ----------------------------------------------------------------------------
Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) return;

  var rawSettings = clay.getSettings(e.response, false);
  var phoneSettings = loadPhoneSettings();

  if (rawSettings.TempUnit && rawSettings.TempUnit.value) {
    phoneSettings.TempUnit = rawSettings.TempUnit.value;
  }
  if (rawSettings.ManualLocation && typeof rawSettings.ManualLocation.value === 'string') {
    phoneSettings.ManualLocation = rawSettings.ManualLocation.value.trim();
  }
  if (rawSettings.CalendarFilter && typeof rawSettings.CalendarFilter.value === 'string') {
    phoneSettings.CalendarFilter = rawSettings.CalendarFilter.value.trim();
  }
  if (rawSettings.CalendarUrl && typeof rawSettings.CalendarUrl.value === 'string') {
    phoneSettings.CalendarUrl = rawSettings.CalendarUrl.value.trim();
  }
  if (rawSettings.Calendar24h && rawSettings.Calendar24h.value) {
    phoneSettings.Calendar24h = rawSettings.Calendar24h.value;
  }
  savePhoneSettings(phoneSettings);

  var watchPayload = {};
  if (rawSettings.ColorTheme && rawSettings.ColorTheme.value !== undefined) {
    watchPayload.ColorTheme = parseInt(rawSettings.ColorTheme.value, 10) || 0;
  }
  if (rawSettings.StepGoal && rawSettings.StepGoal.value !== undefined) {
    watchPayload.StepGoal = parseInt(rawSettings.StepGoal.value, 10) || 10000;
  }
  if (rawSettings.BtVibe && rawSettings.BtVibe.value !== undefined) {
    watchPayload.BtVibe = rawSettings.BtVibe.value ? 1 : 0;
  }

  sendToWatch(watchPayload);
  refreshAll();
});

// ----------------------------------------------------------------------------
// Lifecycle
// ----------------------------------------------------------------------------
Pebble.addEventListener('ready', function () {
  console.log('PebbleKit JS ready');
  refreshAll();
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload && e.payload.RequestRefresh) {
    refreshAll();
  }
});
