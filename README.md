# Docket

A high-contrast daily briefing watchface for the **Pebble Time 2 (`emery`, 200×228, 64-color e-paper)**.

<p align="center">
  <table>
    <tr>
      <td align="center">
        <img src="assets/docket-midnight.png" alt="Midnight Cobalt theme" width="170" /><br />
        <sub><b>Midnight Cobalt</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-daylight.png" alt="Paper Daylight theme" width="170" /><br />
        <sub><b>Paper Daylight</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-forest.png" alt="Forest Tactile theme" width="170" /><br />
        <sub><b>Forest Tactile</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-amber.png" alt="Retro Amber theme" width="170" /><br />
        <sub><b>Retro Amber</b></sub>
      </td>
    </tr>
  </table>
</p>

## Features
- **Bold 60px LECO Clock:** Large, glanceable digital time (`FONT_KEY_LECO_60_BOLD_NUMBERS_AM_PM`, automatic 12h/24h).
- **Clean Top Status Bar:** Matched 18px bold date & battery percentage, color-coded battery gauge, Bluetooth status dot, and Quiet Time crescent moon indicator.
- **High-Contrast Weather (Open-Meteo, No API Key):** Current temperature, daily Hi/Lo (or rain % when ≥ 20%), and custom canvas-drawn weather icons via phone GPS or a manual city in settings.
- **4 Configurable Stat Slots:** Customize the 4 icon+value slots (defaults: **Steps**, **Heart Rate**, **Phone Battery**, and **Next Sunrise/Sunset**) right from Clay settings — choose from **Steps**, **Heart Rate**, **Phone Battery**, **Next Sunrise/Sunset**, **Feels-Like Temp**, **Rain Chance (%)**, **Wind Speed**, **Last Night's Sleep**, **Distance Walked**, **Active Minutes**, **Calories Burned**, or **Off (Blank)**.
- **High-Contrast Next Calendar Appointment:** Solid inverted header banner + 24px bold event title synced directly from your phone's calendars (including Outlook when *Sync calendars* is enabled on Android) via the Pebble app's built-in Calendar plugin, with Timeline Quick View awareness and automatic filtering of Outlook `Canceled:` events.
- **Quiet Time Awareness:** Automatically suppresses Bluetooth-disconnect vibrations while Pebble Quiet Time is active.
- **Phone Settings (`@rebble/clay`):** 4 high-contrast 64-color themes (*Midnight Cobalt*, *Paper Daylight*, *Forest Tactile*, *Retro Amber*), 4 configurable slot pickers, Imperial/Metric units (°F/mi/mph or °C/km/km/h), manual city, BT-disconnect alert toggle, and optional calendar filter.

## Docket Touch (Companion Watchapp)
Because PebbleOS reserves `TouchService` for watchapps (`watchface: false`), this repo also includes **[`docket-app/`](docket-app/)** (**Docket Touch**), a standalone watchapp with a separate UUID that mirrors Docket's exact layout and adds native touchscreen & button screens:
- **Tap Weather** (or press **Up**) → Vertically scrollable **7-Day Forecast** (Today card with temp, condition, Hi/Lo, feels-like, wind speed/direction arrow, and rain % + next 6 days in `24px–28px` bold; drag up/down or use Up/Down buttons to scroll)
- **Tap Steps / HR / Stats** (or press **Select**) → Vertically scrollable **Health Dashboard** (Steps & Daily Pace bar vs. typical average, Distance, Live Heart Rate zone & daily Lo/Avg/Hi range bar, plus Last Night's Sleep & Deep Sleep, Active Minutes, and Calories below)
- **Tap Calendar Card** (or press **Down**) → **3-Event Agenda**; **tap any of the 3 appointments** (or press **Select**) to drill into a vertically scrollable **Event Detail** screen (full title, date & time range, location, calendar name, and meeting notes)
- **Navigation:** Drag up/down or press **Up/Down** to scroll; **tap the top `<` header**, **swipe right**, or press **Back** to return; **swipe left** to cycle between views. Leave it open as your live clock or assign it to a **Quick Launch** button hold.

<p align="center">
  <table>
    <tr>
      <td align="center">
        <img src="assets/docket-touch-weather.png" alt="Docket Touch 7-Day Weather with Wind Arrows" width="160" /><br />
        <sub><b>7-Day Weather</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-touch-health.png" alt="Docket Touch Health Dashboard" width="160" /><br />
        <sub><b>Health &amp; HR Zone</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-touch-health-more.png" alt="Docket Touch Sleep and Activity" width="160" /><br />
        <sub><b>Sleep &amp; Activity</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-touch-agenda.png" alt="Docket Touch 3-Event Agenda" width="160" /><br />
        <sub><b>3-Event Agenda</b></sub>
      </td>
      <td align="center">
        <img src="assets/docket-touch-detail.png" alt="Docket Touch Scrollable Event Detail" width="160" /><br />
        <sub><b>Event Detail</b></sub>
      </td>
    </tr>
  </table>
</p>

## Project Structure
- `package.json` — Pebble Manifest V2 config for **Docket** (`watchface: true`, `emery`)
- `docket-app/` — Companion **Docket Touch** watchapp (`watchface: false`, separate UUID) with native `TouchService` & button overlays
- `wscript` — Pebble SDK Waf build script
- `src/c/main.c` — Native C watchface (4 themes, 4 configurable slots, vector icons, Health Steps/HR/Sleep/Distance/Active/Calories, Quiet Time, Quick View, persistent cache)
- `src/pkjs/config.js` — Clay settings page schema
- `src/pkjs/calendar.js` — Phone calendar event selector & countdown formatter
- `src/pkjs/index.js` — PebbleKit JS for Clay settings, Open-Meteo weather/geocoding, and native Phone Battery & Calendar plugins
- `test/calendar.test.js` — Node.js unit tests for calendar event selection and formatting
- `preview/mockup.html` — Standalone interactive 200×228 browser mockup

## Building & Installing

Requires the [Pebble SDK (`pebble-tool`)](https://developer.repebble.com/) (Linux, macOS, or Windows via WSL):

```bash
# Install JS dependencies (@rebble/clay)
npm install

# Run calendar unit tests
node test/calendar.test.js

# Build the .pbw bundle for Pebble Time 2 (emery)
pebble build

# Run in the local Emery emulator
pebble install --emulator emery

# Push directly to your Pebble Time 2 (with Dev Connection enabled in the Pebble app)
pebble login
pebble install --cloudpebble
```

## Syncing Outlook / Phone Calendars
Docket reads directly from your phone's native calendar database through the Pebble app's built-in **Calendar** plugin:
1. **Outlook on Android:** Open **Outlook → Profile → Settings → your account → Sync calendars (ON)**.
2. **Pebble app:** Grant **Calendar** permission to the Pebble app and to **Docket** when prompted.
3. *(Optional)* In **Docket → Settings**, use **Calendar Filter** to limit events to a specific calendar name (e.g., `Work`).

## License
[MIT](LICENSE)
