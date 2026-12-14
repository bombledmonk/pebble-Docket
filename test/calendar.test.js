const assert = require('assert');
const { selectNextEvent, formatEventTimeLabel } = require('../src/pkjs/calendar');

// Reference local clock: Sun Dec 13, 2026 at 14:05
const now = new Date(2026, 11, 13, 14, 5, 0);
const sec = (d) => Math.floor(d.getTime() / 1000);

const makeInstance = (name, start, end, calendar, allDay = false) => ({
  properties: {
    name: { shortText: { text: name } },
    calendar: { shortText: { text: calendar } },
    starts_at: { timestamp: { value: sec(start) } },
    ends_at: { timestamp: { value: sec(end) } },
    all_day: { boolean: { value: allDay } }
  }
});

// 1. Timed event today beats already-started all-day banner
const instances = [
  makeInstance('Holiday', new Date(2026, 11, 13, 0, 0), new Date(2026, 11, 14, 0, 0), 'Personal', true),
  makeInstance('Design Sync', new Date(2026, 11, 13, 14, 30), new Date(2026, 11, 13, 15, 0), 'Work', false),
  makeInstance('Dinner', new Date(2026, 11, 13, 19, 0), new Date(2026, 11, 13, 20, 0), 'Personal', false)
];

const next1 = selectNextEvent(instances, now, '');
assert(next1);
assert.strictEqual(next1.title, 'Design Sync');
assert.strictEqual(formatEventTimeLabel(next1, now, false), 'IN 25M · 2:30 PM');
assert.strictEqual(formatEventTimeLabel(next1, now, true), 'IN 25M · 14:30');

// 2. Calendar name filter matches case-insensitively
const next2 = selectNextEvent(instances, now, 'personal');
assert(next2);
assert.strictEqual(next2.title, 'Dinner');
assert.strictEqual(formatEventTimeLabel(next2, now, false), 'NEXT · 7:00 PM');

// 3. Falls back to all-day event when no timed events match
const next3 = selectNextEvent([instances[0]], now, '');
assert(next3);
assert.strictEqual(formatEventTimeLabel(next3, now, false), 'TODAY · ALL DAY');

// 4. Ongoing event started 5 min ago shows NOW
const ongoing = [
  makeInstance('Standup', new Date(2026, 11, 13, 14, 0), new Date(2026, 11, 13, 14, 30), 'Work', false)
];
const next4 = selectNextEvent(ongoing, now, '');
assert(next4);
assert.strictEqual(formatEventTimeLabel(next4, now, false), 'NOW · 2:00 PM');

// 5. Outlook "Canceled:" / "Cancelled:" events are filtered out
const withCanceled = [
  makeInstance('Canceled: Old Sync', new Date(2026, 11, 13, 14, 15), new Date(2026, 11, 13, 14, 45), 'Work', false),
  makeInstance('Cancelled: Another', new Date(2026, 11, 13, 14, 20), new Date(2026, 11, 13, 14, 50), 'Work', false),
  makeInstance('Real Meeting', new Date(2026, 11, 13, 15, 0), new Date(2026, 11, 13, 15, 30), 'Work', false)
];
const next5 = selectNextEvent(withCanceled, now, '');
assert(next5);
assert.strictEqual(next5.title, 'Real Meeting');

console.log('All 5 phone calendar tests passed!');
