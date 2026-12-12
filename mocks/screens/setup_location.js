'use strict';
// First boot, after WiFi (new in SkyRadar): "Where are you?". The same signed
// keypad as the Data tab's Latitude and Longitude rows, over the Data page,
// asked twice: latitude here, then longitude.
const k = require('../lib/kit');
const d = require('../lib/data');
const data = require('./settings_data');

function render() {
  return k.sheet({
    active: 'Data',
    body: data.body(),
    overlay: k.keypadModal({
      title: 'Where are you? Latitude', value: d.HOME.lat.toFixed(1), signed: true,
      hint: 'In degrees, south negative. A nearby town will do.',
      save: 'Next', cancelHref: 'SetupJoin', saveHref: 'SetupLongitude',
    }),
  });
}

module.exports = { file: 'SetupLocation', title: 'Setup: where are you? Latitude', group: 'Setup', interactive: true, render };
