// ============================================================================
// Lightweight iCalendar (.ics) parser for PebbleKit JS
// Finds the next upcoming appointment within a 7-day window, supporting:
//   - RFC 5545 folded lines and escaped text
//   - UTC, floating local, TZID, and all-day DATE values
//   - Common DAILY & WEEKLY RRULE recurrences (INTERVAL, BYDAY, COUNT, UNTIL)
//   - EXDATE exclusions and STATUS:CANCELLED filtering
// ============================================================================

var DAY_NAMES = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'];
var BYDAY_MAP = { SU: 0, MO: 1, TU: 2, WE: 3, TH: 4, FR: 5, SA: 6 };

function unfoldLines(icsText) {
  return icsText
    .replace(/\r\n/g, '\n')
    .replace(/\r/g, '\n')
    .replace(/\n[ \t]/g, '')
    .split('\n');
}

function unescapeIcsText(str) {
  if (!str) return '';
  return str
    .replace(/\\n/gi, ' ')
    .replace(/\\,/g, ',')
    .replace(/\\;/g, ';')
    .replace(/\\\\/g, '\\')
    .replace(/\s+/g, ' ')
    .trim();
}

function parseIcsDate(value, params) {
  if (!value) return null;
  var clean = value.trim();
  var isDateOnly =
    (params && params.indexOf('VALUE=DATE') !== -1 && params.indexOf('VALUE=DATE-TIME') === -1) ||
    /^\d{8}$/.test(clean);

  var m = /^(\d{4})(\d{2})(\d{2})(?:T(\d{2})(\d{2})(\d{2})(Z)?)?$/.exec(clean);
  if (!m) return null;

  var year = parseInt(m[1], 10);
  var month = parseInt(m[2], 10) - 1;
  var day = parseInt(m[3], 10);
  var hour = m[4] ? parseInt(m[4], 10) : 0;
  var min = m[5] ? parseInt(m[5], 10) : 0;
  var sec = m[6] ? parseInt(m[6], 10) : 0;
  var isUtc = m[7] === 'Z';

  var date = isUtc
    ? new Date(Date.UTC(year, month, day, hour, min, sec))
    : new Date(year, month, day, hour, min, sec);

  return { date: date, allDay: isDateOnly };
}

function parseRRule(rruleStr) {
  var rule = {};
  if (!rruleStr) return rule;
  var parts = rruleStr.split(';');
  for (var i = 0; i < parts.length; i++) {
    var kv = parts[i].split('=');
    if (kv.length === 2) {
      rule[kv[0].toUpperCase()] = kv[1].toUpperCase();
    }
  }
  return rule;
}

function parseExDates(exdateValues) {
  var set = {};
  for (var i = 0; i < exdateValues.length; i++) {
    var item = exdateValues[i];
    var parts = item.value.split(',');
    for (var j = 0; j < parts.length; j++) {
      var parsed = parseIcsDate(parts[j], item.params);
      if (parsed) {
        set[parsed.date.getTime()] = true;
        // Also key by YYYY-MM-DD for all-day / timezone-shifted exclusions
        set[dateKey(parsed.date)] = true;
      }
    }
  }
  return set;
}

function dateKey(d) {
  return d.getFullYear() + '-' + d.getMonth() + '-' + d.getDate();
}

function addDaysPreservingTime(baseDate, days) {
  return new Date(
    baseDate.getFullYear(),
    baseDate.getMonth(),
    baseDate.getDate() + days,
    baseDate.getHours(),
    baseDate.getMinutes(),
    baseDate.getSeconds()
  );
}

function expandEventInstances(evt, windowStart, windowEnd) {
  var instances = [];
  var startInfo = parseIcsDate(evt.dtstart, evt.dtstartParams);
  if (!startInfo) return instances;

  var start = startInfo.date;
  var endInfo = evt.dtend ? parseIcsDate(evt.dtend, evt.dtendParams) : null;
  var durationMs = endInfo
    ? Math.max(0, endInfo.date.getTime() - start.getTime())
    : startInfo.allDay
      ? 24 * 60 * 60 * 1000
      : 60 * 60 * 1000;

  var exDates = parseExDates(evt.exdates || []);
  var isExcluded = function (d) {
    return !!exDates[d.getTime()] || (startInfo.allDay && !!exDates[dateKey(d)]);
  };

  if (!evt.rrule) {
    var end = new Date(start.getTime() + durationMs);
    if (end.getTime() > windowStart.getTime() && start.getTime() <= windowEnd.getTime() && !isExcluded(start)) {
      instances.push({
        start: start,
        end: end,
        allDay: startInfo.allDay,
        title: evt.summary
      });
    }
    return instances;
  }

  var rule = parseRRule(evt.rrule);
  var freq = rule.FREQ;
  var interval = rule.INTERVAL ? Math.max(1, parseInt(rule.INTERVAL, 10)) : 1;
  var countLimit = rule.COUNT ? parseInt(rule.COUNT, 10) : 0;
  var untilDate = rule.UNTIL ? parseIcsDate(rule.UNTIL, '') : null;
  var untilMs = untilDate ? untilDate.date.getTime() : windowEnd.getTime();
  var maxMs = Math.min(windowEnd.getTime(), untilMs);

  if (start.getTime() > maxMs) return instances;

  if (freq === 'DAILY') {
    var dayDiff = Math.floor((windowStart.getTime() - start.getTime()) / (24 * 60 * 60 * 1000));
    var stepIndex = dayDiff > 0 ? Math.floor(dayDiff / interval) : 0;
    var guard = 0;
    while (guard < 64) {
      guard++;
      if (countLimit && stepIndex >= countLimit) break;
      var occStart = addDaysPreservingTime(start, stepIndex * interval);
      if (occStart.getTime() > maxMs) break;
      var occEnd = new Date(occStart.getTime() + durationMs);
      if (occEnd.getTime() > windowStart.getTime() && !isExcluded(occStart)) {
        instances.push({ start: occStart, end: occEnd, allDay: startInfo.allDay, title: evt.summary });
      }
      stepIndex++;
    }
  } else if (freq === 'WEEKLY') {
    var byDays = [];
    if (rule.BYDAY) {
      var tokens = rule.BYDAY.split(',');
      for (var t = 0; t < tokens.length; t++) {
        var code = tokens[t].slice(-2);
        if (BYDAY_MAP[code] !== undefined) byDays.push(BYDAY_MAP[code]);
      }
    }
    if (byDays.length === 0) {
      byDays.push(start.getDay());
    }
    byDays.sort(function (a, b) { return a - b; });

    // Start from the Sunday of the anchor event's week
    var anchorWeekStart = addDaysPreservingTime(start, -start.getDay());
    var weeksDiff = Math.floor((windowStart.getTime() - anchorWeekStart.getTime()) / (7 * 24 * 60 * 60 * 1000));
    var weekIndex = weeksDiff > 0 ? Math.floor(weeksDiff / interval) : 0;

    // If COUNT is specified, iterate from week 0 so COUNT stays exact
    if (countLimit) {
      weekIndex = 0;
    }

    var emitted = 0;
    var weekGuard = 0;
    while (weekGuard < 520) {
      weekGuard++;
      var weekBase = addDaysPreservingTime(anchorWeekStart, weekIndex * interval * 7);
      if (weekBase.getTime() > maxMs + 7 * 24 * 60 * 60 * 1000) break;

      for (var d = 0; d < byDays.length; d++) {
        var occ = addDaysPreservingTime(weekBase, byDays[d]);
        if (occ.getTime() < start.getTime()) continue;
        if (occ.getTime() > maxMs) {
          weekGuard = 9999;
          break;
        }
        emitted++;
        if (countLimit && emitted > countLimit) {
          weekGuard = 9999;
          break;
        }
        var endOcc = new Date(occ.getTime() + durationMs);
        if (endOcc.getTime() > windowStart.getTime() && !isExcluded(occ)) {
          instances.push({ start: occ, end: endOcc, allDay: startInfo.allDay, title: evt.summary });
        }
      }
      weekIndex++;
    }
  } else {
    // Fallback for MONTHLY/YEARLY: include the base occurrence if within range
    var baseEnd = new Date(start.getTime() + durationMs);
    if (baseEnd.getTime() > windowStart.getTime() && start.getTime() <= windowEnd.getTime() && !isExcluded(start)) {
      instances.push({ start: start, end: baseEnd, allDay: startInfo.allDay, title: evt.summary });
    }
  }

  return instances;
}

function findNextEvent(icsText, nowDate) {
  var now = nowDate || new Date();
  // Include events that started up to 10 minutes ago (if still ongoing) and look 7 days ahead
  var windowStart = new Date(now.getTime() - 10 * 60 * 1000);
  var windowEnd = new Date(now.getTime() + 7 * 24 * 60 * 60 * 1000);

  var lines = unfoldLines(icsText);
  var inEvent = false;
  var current = null;
  var candidates = [];

  for (var i = 0; i < lines.length; i++) {
    var line = lines[i];
    if (line === 'BEGIN:VEVENT') {
      inEvent = true;
      current = { summary: '', exdates: [] };
      continue;
    }
    if (line === 'END:VEVENT') {
      if (current && current.dtstart && current.status !== 'CANCELLED') {
        if (!current.summary) current.summary = 'Busy';
        var expanded = expandEventInstances(current, windowStart, windowEnd);
        for (var j = 0; j < expanded.length; j++) {
          var inst = expanded[j];
          // Prefer events starting in the future OR started <= 10 min ago and still active
          if (inst.start.getTime() >= windowStart.getTime() && inst.end.getTime() > now.getTime()) {
            candidates.push(inst);
          }
        }
      }
      inEvent = false;
      current = null;
      continue;
    }
    if (!inEvent || !current) continue;

    var colonIdx = line.indexOf(':');
    if (colonIdx === -1) continue;
    var left = line.slice(0, colonIdx);
    var value = line.slice(colonIdx + 1);
    var semiIdx = left.indexOf(';');
    var propName = (semiIdx === -1 ? left : left.slice(0, semiIdx)).toUpperCase();
    var params = semiIdx === -1 ? '' : left.slice(semiIdx + 1).toUpperCase();

    if (propName === 'SUMMARY') {
      current.summary = unescapeIcsText(value);
    } else if (propName === 'DTSTART') {
      current.dtstart = value;
      current.dtstartParams = params;
    } else if (propName === 'DTEND') {
      current.dtend = value;
      current.dtendParams = params;
    } else if (propName === 'RRULE') {
      current.rrule = value;
    } else if (propName === 'STATUS') {
      current.status = value.trim().toUpperCase();
    } else if (propName === 'EXDATE') {
      current.exdates.push({ value: value, params: params });
    }
  }

  if (candidates.length === 0) return null;

  // Sort earliest start first; timed events beat all-day events starting at the same moment
  candidates.sort(function (a, b) {
    if (a.start.getTime() !== b.start.getTime()) {
      return a.start.getTime() - b.start.getTime();
    }
    return (a.allDay ? 1 : 0) - (b.allDay ? 1 : 0);
  });

  return candidates[0];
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

function formatEventTimeLabel(evt, nowDate, use24h) {
  if (!evt) return 'NO EVENTS';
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

module.exports = {
  findNextEvent: findNextEvent,
  formatEventTimeLabel: formatEventTimeLabel
};
