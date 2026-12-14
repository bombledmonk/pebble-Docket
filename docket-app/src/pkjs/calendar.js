// ============================================================================
// Phone Calendar event selection & countdown formatting for Docket Touch
// Consumes instances from Pebble's built-in calendar/event plugin.
// ============================================================================

var DAY_NAMES = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'];
var MONTH_NAMES = ['JAN', 'FEB', 'MAR', 'APR', 'MAY', 'JUN', 'JUL', 'AUG', 'SEP', 'OCT', 'NOV', 'DEC'];

function extractTextProp(prop) {
  if (!prop) return '';
  if (prop.longText && prop.longText.text) return prop.longText.text;
  if (prop.shortText && prop.shortText.text) return prop.shortText.text;
  return '';
}

function cleanDescriptionText(raw) {
  if (!raw) return '';
  return raw
    .replace(/<br\s*\/?>/gi, '\n')
    .replace(/<\/p>/gi, '\n')
    .replace(/<[^>]+>/g, ' ')
    .replace(/&nbsp;/gi, ' ')
    .replace(/&amp;/gi, '&')
    .replace(/&lt;/gi, '<')
    .replace(/&gt;/gi, '>')
    .replace(/&quot;/gi, '"')
    .replace(/&#39;/gi, "'")
    .replace(/\r\n?/g, '\n')
    .replace(/[ \t]+/g, ' ')
    .replace(/\n[ \t]+/g, '\n')
    .replace(/\n{3,}/g, '\n\n')
    .trim();
}

function extractTimestampMs(prop) {
  if (!prop || !prop.timestamp || prop.timestamp.value === undefined || prop.timestamp.value === null) {
    return null;
  }
  var val = Number(prop.timestamp.value);
  if (isNaN(val)) return null;
  // Built-in plugin emits Unix seconds; accept milliseconds defensively
  return val < 1000000000000 ? val * 1000 : val;
}

function selectUpcomingEvents(instances, nowDate, filterText, limit) {
  var now = nowDate || new Date();
  var cutoffStartMs = now.getTime() - 10 * 60 * 1000;
  var filterLower = (filterText || '').trim().toLowerCase();
  var maxCount = limit || 3;

  var candidates = [];
  for (var i = 0; i < (instances || []).length; i++) {
    var props = instances[i].properties || {};
    var title = extractTextProp(props.name) || 'Busy';
    var titleLower = title.toLowerCase();
    if (titleLower.indexOf('canceled:') === 0 || titleLower.indexOf('cancelled:') === 0) {
      continue;
    }
    var location = extractTextProp(props.location);
    var description = cleanDescriptionText(extractTextProp(props.description));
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

    if (endMs <= now.getTime()) continue;
    if (!allDay && startMs < cutoffStartMs) continue;

    candidates.push({
      start: new Date(startMs),
      end: new Date(endMs),
      allDay: allDay,
      title: title,
      location: location,
      calendar: calName,
      description: description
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

  return candidates.slice(0, maxCount);
}

function selectNextEvent(instances, nowDate, filterText) {
  var list = selectUpcomingEvents(instances, nowDate, filterText, 1);
  return list.length > 0 ? list[0] : null;
}

function formatClockTime(d, use24h) {
  var h = d.getHours();
  var m = d.getMinutes();
  var mm = m < 10 ? '0' + m : '' + m;
  if (use24h) {
    var hh = h < 10 ? '0' + h : '' + h;
    return hh + ':' + mm;
  }
  var suffix = h >= 12 ? 'PM' : 'AM';
  var h12 = h % 12;
  if (h12 === 0) h12 = 12;
  return h12 + ':' + mm + ' ' + suffix;
}

function formatShortClockTime(d, use24h) {
  var h = d.getHours();
  var m = d.getMinutes();
  var mm = m < 10 ? '0' + m : '' + m;
  if (use24h) {
    var hh = h < 10 ? '0' + h : '' + h;
    return hh + ':' + mm;
  }
  var suffix = h >= 12 ? 'P' : 'A';
  var h12 = h % 12;
  if (h12 === 0) h12 = 12;
  return h12 + ':' + mm + suffix;
}

function formatEventTimeLabel(evt, nowDate, use24h) {
  if (!evt) return 'CLEAR';
  var now = nowDate || new Date();
  var diffMin = Math.round((evt.start.getTime() - now.getTime()) / 60000);

  var isSameDay =
    evt.start.getFullYear() === now.getFullYear() &&
    evt.start.getMonth() === now.getMonth() &&
    evt.start.getDate() === now.getDate();

  var tomorrow = new Date(now.getFullYear(), now.getMonth(), now.getDate() + 1);
  var isTomorrow =
    evt.start.getFullYear() === tomorrow.getFullYear() &&
    evt.start.getMonth() === tomorrow.getMonth() &&
    evt.start.getDate() === tomorrow.getDate();

  if (evt.allDay) {
    if (isSameDay) return 'TODAY · ALL DAY';
    if (isTomorrow) return 'TOM · ALL DAY';
    return DAY_NAMES[evt.start.getDay()] + ' · ALL DAY';
  }

  var timeStr = formatClockTime(evt.start, use24h);
  if (diffMin <= 0) {
    return 'NOW · ' + timeStr;
  }
  if (diffMin < 60) {
    return 'IN ' + diffMin + 'M · ' + timeStr;
  }
  if (isSameDay) {
    return 'NEXT · ' + timeStr;
  }
  if (isTomorrow) {
    return 'TOM · ' + timeStr;
  }
  return DAY_NAMES[evt.start.getDay()] + ' · ' + timeStr;
}

function formatEventRange(evt, nowDate, use24h) {
  if (!evt) return '';
  if (evt.allDay) return formatEventTimeLabel(evt, nowDate, use24h);
  return formatShortClockTime(evt.start, use24h) + ' - ' + formatShortClockTime(evt.end, use24h);
}

function formatEventDetailWhen(evt, nowDate, use24h) {
  if (!evt) return '';
  var datePart = DAY_NAMES[evt.start.getDay()] + ', ' +
                 MONTH_NAMES[evt.start.getMonth()] + ' ' +
                 evt.start.getDate();
  if (evt.allDay) {
    return datePart + '\nALL DAY';
  }
  return datePart + '\n' + formatClockTime(evt.start, use24h) + ' - ' + formatClockTime(evt.end, use24h);
}

module.exports = {
  selectNextEvent: selectNextEvent,
  selectUpcomingEvents: selectUpcomingEvents,
  formatEventTimeLabel: formatEventTimeLabel,
  formatEventRange: formatEventRange,
  formatEventDetailWhen: formatEventDetailWhen
};
