// ============================================================================
// Docket — PebbleKit JS companion script
//   - Clay phone settings page (@rebble/clay) with 4 configurable stat slots
//   - Open-Meteo weather (current, feels-like, Hi/Lo, rain %, wind, sun event)
//   - Native Phone Battery plugin (phone/phone_state)
//   - Native Phone Calendar plugin (calendar/event, next appointment)
// ============================================================================

var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var calendar = require('./calendar');

var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

var STORAGE_KEY = 'pt2_dashboard_phone_settings_v1';
var calendarSub = null;
var phoneStateSub = null;
var latestPluginInstances = null;

function loadPhoneSettings() {
  var defaults = {
    TempUnit: 'F',
    ManualLocation: '',
    CalendarFilter: '',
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
  if ((code >= 71 && code <= 77) || (code >= 85 && code <= 86)) return { icon: 6, label: 'Snow' };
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

// Parse Open-Meteo local ISO timestamp "YYYY-MM-DDTHH:MM" into a local Date
function parseLocalIso(isoStr) {
  if (!isoStr) return null;
  var m = /^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2})/.exec(isoStr);
  if (!m) return null;
  return new Date(
    parseInt(m[1], 10),
    parseInt(m[2], 10) - 1,
    parseInt(m[3], 10),
    parseInt(m[4], 10),
    parseInt(m[5], 10),
    0
  );
}

function formatCompactTime(d, use24h) {
  var h = d.getHours();
  var m = d.getMinutes();
  var mm = m < 10 ? '0' + m : '' + m;
  if (use24h) {
    var hh = h < 10 ? '0' + h : '' + h;
    return hh + ':' + mm;
  }
  var h12 = h % 12;
  if (h12 === 0) h12 = 12;
  return h12 + ':' + mm;
}

function pickNextSunEvent(daily, use24h) {
  if (!daily || !daily.sunrise || !daily.sunset) {
    return { label: '--:--', isRise: 1 };
  }
  var now = new Date();
  var candidates = [];
  for (var i = 0; i < daily.sunrise.length; i++) {
    var sr = parseLocalIso(daily.sunrise[i]);
    if (sr && sr.getTime() > now.getTime()) {
      candidates.push({ date: sr, isRise: 1 });
    }
  }
  for (var j = 0; j < daily.sunset.length; j++) {
    var ss = parseLocalIso(daily.sunset[j]);
    if (ss && ss.getTime() > now.getTime()) {
      candidates.push({ date: ss, isRise: 0 });
    }
  }
  candidates.sort(function (a, b) {
    return a.date.getTime() - b.date.getTime();
  });
  if (candidates.length === 0) {
    return { label: '--:--', isRise: 1 };
  }
  return {
    label: formatCompactTime(candidates[0].date, use24h),
    isRise: candidates[0].isRise
  };
}

// ----------------------------------------------------------------------------
// Weather via Open-Meteo (no API key required)
// ----------------------------------------------------------------------------
function fetchWeatherForCoords(lat, lon) {
  var settings = loadPhoneSettings();
  var isMetric = settings.TempUnit === 'C';
  var unitParam = isMetric ? 'celsius' : 'fahrenheit';
  var windParam = isMetric ? 'kmh' : 'mph';
  var use24h = settings.Calendar24h === '24';

  var url =
    'https://api.open-meteo.com/v1/forecast?latitude=' +
    encodeURIComponent(lat) +
    '&longitude=' +
    encodeURIComponent(lon) +
    '&current=temperature_2m,apparent_temperature,weather_code,wind_speed_10m' +
    '&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset' +
    '&forecast_days=2&timezone=auto&temperature_unit=' +
    unitParam +
    '&wind_speed_unit=' +
    windParam;

  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    if (xhr.status !== 200) {
      console.log('Weather HTTP error:', xhr.status);
      return;
    }
    try {
      var data = JSON.parse(xhr.responseText);
      var temp = Math.round(data.current.temperature_2m);
      var feels = data.current.apparent_temperature !== undefined
        ? Math.round(data.current.apparent_temperature)
        : temp;
      var wind = data.current.wind_speed_10m !== undefined
        ? Math.round(data.current.wind_speed_10m)
        : 0;
      var mapped = mapWmoWeather(data.current.weather_code);
      var hi = data.daily && data.daily.temperature_2m_max ? Math.round(data.daily.temperature_2m_max[0]) : temp;
      var lo = data.daily && data.daily.temperature_2m_min ? Math.round(data.daily.temperature_2m_min[0]) : temp;
      var precip =
        data.daily && data.daily.precipitation_probability_max
          ? Math.round(data.daily.precipitation_probability_max[0] || 0)
          : 0;
      var sun = pickNextSunEvent(data.daily, use24h);

      var subline = precip >= 20 ? (hi + '/' + lo + ' ' + precip + '%') : (hi + '°/' + lo + '°');

      sendToWatch({
        WeatherTemp: temp,
        WeatherHigh: hi,
        WeatherLow: lo,
        WeatherPrecip: precip,
        WeatherFeelsLike: feels,
        WeatherWind: wind,
        WeatherCondition: subline,
        WeatherIcon: mapped.icon,
        SunTime: sun.label,
        SunIsRise: sun.isRise,
        UseMetric: isMetric ? 1 : 0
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
// Native Phone Battery Plugin (phone/phone_state)
// ----------------------------------------------------------------------------
function startPhoneStateSubscription() {
  if (typeof Pebble.subscribeToSource !== 'function' || phoneStateSub) return;

  try {
    phoneStateSub = Pebble.subscribeToSource({
      category: 'phone',
      item: 'phone_state',
      properties: ['battery_level'],
      onData: function (envelope) {
        var instances = envelope && envelope.instances ? envelope.instances : [];
        if (instances.length === 0) return;
        var props = instances[0].properties || {};
        var batProp = props.battery_level;
        var pct = null;
        if (batProp && batProp.numericValue && batProp.numericValue.value !== undefined) {
          pct = Math.round(Number(batProp.numericValue.value));
        } else if (batProp && batProp.shortText && batProp.shortText.text) {
          var parsed = parseInt(batProp.shortText.text, 10);
          if (!isNaN(parsed)) pct = parsed;
        }
        if (pct !== null && pct >= 0 && pct <= 100) {
          sendToWatch({ PhoneBattery: pct });
        }
      },
      onError: function (err) {
        console.log('Phone state plugin error:', JSON.stringify(err));
      }
    });
  } catch (e) {
    console.log('Failed to subscribe to phone state:', e);
  }
}

// ----------------------------------------------------------------------------
// Native Phone Calendar Plugin (calendar/event — next upcoming appointment)
// ----------------------------------------------------------------------------
function pushNextFromPluginInstances(instances) {
  var settings = loadPhoneSettings();
  var use24h = settings.Calendar24h === '24';
  var now = new Date();
  var evt = calendar.selectNextEvent(instances, now, settings.CalendarFilter);

  if (evt) {
    sendToWatch({
      CalendarTime: calendar.formatEventTimeLabel(evt, now, use24h),
      CalendarTitle: evt.title.slice(0, 44)
    });
  } else {
    sendToWatch({
      CalendarTime: 'CLEAR',
      CalendarTitle: 'No upcoming events'
    });
  }
}

function startPhoneCalendarSubscription() {
  if (typeof Pebble.subscribeToSource !== 'function') {
    sendToWatch({
      CalendarTime: 'CALENDAR',
      CalendarTitle: 'Requires Pebble app 2+'
    });
    return;
  }

  if (calendarSub) {
    if (latestPluginInstances !== null) {
      pushNextFromPluginInstances(latestPluginInstances);
    }
    return;
  }

  try {
    calendarSub = Pebble.subscribeToSource({
      category: 'calendar',
      item: 'event',
      properties: ['name', 'starts_at', 'ends_at', 'all_day', 'calendar'],
      onData: function (envelope) {
        latestPluginInstances = (envelope && envelope.instances) ? envelope.instances : [];
        pushNextFromPluginInstances(latestPluginInstances);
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

function refreshAll() {
  fetchWeather();
  startPhoneCalendarSubscription();
  startPhoneStateSubscription();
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
  if (rawSettings.Calendar24h && rawSettings.Calendar24h.value) {
    phoneSettings.Calendar24h = rawSettings.Calendar24h.value;
  }
  savePhoneSettings(phoneSettings);

  var watchPayload = {
    UseMetric: phoneSettings.TempUnit === 'C' ? 1 : 0
  };
  if (rawSettings.ColorTheme && rawSettings.ColorTheme.value !== undefined) {
    watchPayload.ColorTheme = parseInt(rawSettings.ColorTheme.value, 10) || 0;
  }
  if (rawSettings.Slot1 && rawSettings.Slot1.value !== undefined) {
    watchPayload.Slot1 = parseInt(rawSettings.Slot1.value, 10);
  }
  if (rawSettings.Slot2 && rawSettings.Slot2.value !== undefined) {
    watchPayload.Slot2 = parseInt(rawSettings.Slot2.value, 10);
  }
  if (rawSettings.Slot3 && rawSettings.Slot3.value !== undefined) {
    watchPayload.Slot3 = parseInt(rawSettings.Slot3.value, 10);
  }
  if (rawSettings.Slot4 && rawSettings.Slot4.value !== undefined) {
    watchPayload.Slot4 = parseInt(rawSettings.Slot4.value, 10);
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
  console.log('Docket PKJS ready');
  refreshAll();
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload && e.payload.RequestRefresh) {
    refreshAll();
  }
});
