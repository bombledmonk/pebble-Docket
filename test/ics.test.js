const assert = require('assert');
const { findNextEvent, formatEventTimeLabel } = require('../src/pkjs/ics');

// Fixed reference clock: Fri Dec 11, 2026 at 14:05 local time
const now = new Date(2026, 11, 11, 14, 5, 0);

// 1. Folded lines, escaped punctuation, cancelled event skipped, picks soonest upcoming
const sampleIcs = [
  'BEGIN:VCALENDAR',
  'VERSION:2.0',
  'BEGIN:VEVENT',
  'SUMMARY:Cancelled Meeting',
  'STATUS:CANCELLED',
  'DTSTART:20261211T141500',
  'DTEND:20261211T150000',
  'END:VEVENT',
  'BEGIN:VEVENT',
  'SUMMARY:Design Sync\\, Q1',
  '  Roadmap',
  'DTSTART:20261211T143000',
  'DTEND:20261211T150000',
  'END:VEVENT',
  'BEGIN:VEVENT',
  'SUMMARY:Later Dinner',
  'DTSTART:20261211T190000',
  'DTEND:20261211T203000',
  'END:VEVENT',
  'END:VCALENDAR'
].join('\r\n');

const evt1 = findNextEvent(sampleIcs, now);
assert(evt1, 'Expected an upcoming event');
assert.strictEqual(evt1.title, 'Design Sync, Q1 Roadmap');
assert.strictEqual(formatEventTimeLabel(evt1, now, false), 'IN 25M · 2:30 PM');
assert.strictEqual(formatEventTimeLabel(evt1, now, true), 'IN 25M · 14:30');

// 2. Weekly RRULE with BYDAY + EXDATE skipping today's instance -> picks Monday
const weeklyIcs = [
  'BEGIN:VCALENDAR',
  'BEGIN:VEVENT',
  'SUMMARY:Team Standup',
  'DTSTART:20261102T150000',
  'DTEND:20261102T153000',
  'RRULE:FREQ=WEEKLY;BYDAY=MO,FR',
  'EXDATE:20261211T150000',
  'END:VEVENT',
  'END:VCALENDAR'
].join('\r\n');

const evt2 = findNextEvent(weeklyIcs, now);
assert(evt2, 'Expected next non-excluded weekly occurrence');
assert.strictEqual(evt2.title, 'Team Standup');
assert.strictEqual(evt2.start.getDate(), 14); // Monday Dec 14, 2026
assert.strictEqual(formatEventTimeLabel(evt2, now, false), 'MON · 3:00 PM');

// 3. Daily RRULE starting in the past -> finds tomorrow's occurrence
const dailyIcs = [
  'BEGIN:VCALENDAR',
  'BEGIN:VEVENT',
  'SUMMARY:Morning Coffee',
  'DTSTART:20261201T090000',
  'DTEND:20261201T093000',
  'RRULE:FREQ=DAILY;INTERVAL=1',
  'END:VEVENT',
  'END:VCALENDAR'
].join('\r\n');

const evt3 = findNextEvent(dailyIcs, now);
assert(evt3, 'Expected daily recurrence');
assert.strictEqual(evt3.start.getDate(), 12);
assert.strictEqual(formatEventTimeLabel(evt3, now, false), 'TOM · 9:00 AM');

// 4. All-day event tomorrow
const allDayIcs = [
  'BEGIN:VCALENDAR',
  'BEGIN:VEVENT',
  'SUMMARY:Hackathon Day',
  'DTSTART;VALUE=DATE:20261212',
  'DTEND;VALUE=DATE:20261213',
  'END:VEVENT',
  'END:VCALENDAR'
].join('\r\n');

const evt4 = findNextEvent(allDayIcs, now);
assert(evt4, 'Expected all-day event');
assert.strictEqual(evt4.allDay, true);
assert.strictEqual(formatEventTimeLabel(evt4, now, false), 'TOM · ALL DAY');

// 5. Ongoing event that started 5 minutes ago
const ongoingIcs = [
  'BEGIN:VCALENDAR',
  'BEGIN:VEVENT',
  'SUMMARY:1:1 Check-in',
  'DTSTART:20261211T140000',
  'DTEND:20261211T143000',
  'END:VEVENT',
  'END:VCALENDAR'
].join('\r\n');

const evt5 = findNextEvent(ongoingIcs, now);
assert(evt5, 'Expected ongoing event');
assert.strictEqual(formatEventTimeLabel(evt5, now, false), 'NOW · 2:00 PM');

console.log('All 5 .ics parser tests passed!');
