'use strict';
// Settings, Data tab: SigenStorPanel's signed keypad, opened from the
// Latitude row, showing its error line for a value that cannot be a latitude.
const k = require('../lib/kit');
const data = require('./settings_data');

function render() {
  return k.sheet({
    active: 'Data',
    body: data.body(),
    overlay: k.keypadModal({
      title: 'Latitude', value: '512.0', signed: true,
      error: 'Between -90 and 90. South is negative.',
      cancelHref: 'SettingsData', saveHref: 'SettingsData',
    }),
  });
}

module.exports = { file: 'SettingsDataKeypad', title: 'Settings: latitude keypad', group: 'Settings', interactive: true, render };
