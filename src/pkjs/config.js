// Clay configuration schema for Docket (Pebble Time 2)
module.exports = [
  {
    type: 'heading',
    defaultValue: 'Docket Settings'
  },
  {
    type: 'text',
    defaultValue: 'Customize themes, weather, alerts, and next calendar event for your Pebble Time 2.'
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
        defaultValue: 'Weather (Open-Meteo)'
      },
      {
        type: 'select',
        id: 'TempUnit',
        defaultValue: 'F',
        label: 'Temperature Units',
        options: [
          { label: 'Fahrenheit (°F)', value: 'F' },
          { label: 'Celsius (°C)', value: 'C' }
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
        label: 'Event Time Format',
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
