// Clay configuration schema for Docket (Pebble Time 2)

var SLOT_OPTIONS = [
  { label: 'Steps', value: '1' },
  { label: 'Heart Rate', value: '2' },
  { label: 'Phone Battery', value: '3' },
  { label: 'Next Sunrise / Sunset', value: '4' },
  { label: 'Feels-Like Temp', value: '5' },
  { label: 'Rain Chance (%)', value: '6' },
  { label: 'Wind Speed', value: '7' },
  { label: 'Last Night Sleep', value: '8' },
  { label: 'Distance Walked', value: '9' },
  { label: 'Active Minutes', value: '10' },
  { label: 'Calories Burned', value: '11' },
  { label: 'Off (Blank)', value: '0' }
];

module.exports = [
  {
    type: 'heading',
    defaultValue: 'Docket Settings'
  },
  {
    type: 'text',
    defaultValue: 'Customize themes, configurable stat slots, weather, and calendar sync for your Pebble Time 2.'
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Appearance'
      },
      {
        type: 'select',
        messageKey: 'ColorTheme',
        defaultValue: '0',
        label: 'Color Theme',
        options: [
          { label: 'Midnight Cobalt (Dark)', value: '0' },
          { label: 'Paper Daylight (Light)', value: '1' },
          { label: 'Forest Tactile (Dark Green)', value: '2' },
          { label: 'Retro Amber (Dark Warm)', value: '3' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Configurable Slots'
      },
      {
        type: 'select',
        messageKey: 'Slot1',
        defaultValue: '1',
        label: 'Top-Right (beside Weather)',
        options: SLOT_OPTIONS
      },
      {
        type: 'select',
        messageKey: 'Slot2',
        defaultValue: '2',
        label: 'Mid-Right (below Top-Right)',
        options: SLOT_OPTIONS
      },
      {
        type: 'select',
        messageKey: 'Slot3',
        defaultValue: '3',
        label: 'Lower-Left Strip',
        options: SLOT_OPTIONS
      },
      {
        type: 'select',
        messageKey: 'Slot4',
        defaultValue: '4',
        label: 'Lower-Right Strip',
        options: SLOT_OPTIONS
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Alerts'
      },
      {
        type: 'toggle',
        messageKey: 'BtVibe',
        label: 'Vibrate on Bluetooth Disconnect',
        defaultValue: true,
        description: 'Automatically muted while Pebble Quiet Time is active.'
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Weather & Units'
      },
      {
        type: 'select',
        id: 'TempUnit',
        defaultValue: 'F',
        label: 'Units',
        options: [
          { label: 'Imperial (°F, mi, mph)', value: 'F' },
          { label: 'Metric (°C, km, km/h)', value: 'C' }
        ]
      },
      {
        type: 'input',
        id: 'ManualLocation',
        defaultValue: '',
        label: 'Manual City (Optional)',
        description: 'Leave blank to use phone GPS. Example: "Austin" or "Chicago, US".',
        attributes: {
          placeholder: 'Use GPS'
        }
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Next Calendar Appointment'
      },
      {
        type: 'input',
        id: 'CalendarFilter',
        defaultValue: '',
        label: 'Calendar Filter (Optional)',
        description: 'Reads directly from your phone calendars (including Outlook when Calendar Sync is on). Leave blank for all calendars, or type part of a calendar name (e.g. "Work" or your email).',
        attributes: {
          placeholder: 'All phone calendars'
        }
      },
      {
        type: 'input',
        id: 'CalendarUrl',
        defaultValue: '',
        label: 'Custom .ics URL Override (Optional)',
        description: 'Only needed if you want to pull from a web iCal (.ics) feed instead of your phone calendar.',
        attributes: {
          placeholder: 'Leave blank to use phone calendar',
          type: 'url'
        }
      },
      {
        type: 'select',
        id: 'Calendar24h',
        defaultValue: '12',
        label: 'Event & Sun Time Format',
        options: [
          { label: '12-hour (2:30 PM)', value: '12' },
          { label: '24-hour (14:30)', value: '24' }
        ]
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save Settings'
  }
];
