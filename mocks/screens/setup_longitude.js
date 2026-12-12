'use strict';
// First boot: the second half of "Where are you?". Save starts the radar.
const k = require('../lib/kit');
const d = require('../lib/data');
const data = require('./settings_data');

function render() {
  return k.sheet({
    active: 'Data',
    body: data.body(),
    overlay: k.keypadModal({
      title: 'Where are you? Longitude', value: d.HOME.lon.toFixed(1), signed: true,
      hint: 'In degrees, west negative.',
      cancel: 'Back', cancelHref: 'SetupLocation', saveHref: 'Main',
    }),
  });
}

module.exports = { file: 'SetupLongitude', title: 'Setup: where are you? Longitude', group: 'Setup', interactive: true, render };
