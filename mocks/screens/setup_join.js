'use strict';
// First boot: the "Join <SSID>" panel with SigenStorPanel's keyboard on its
// default lower-case layout. The password is masked until Show is pressed;
// the status line is empty until Join is tapped.
const k = require('../lib/kit');
const wifi = require('./settings_wifi');

function render() {
  return k.sheet({
    active: 'WiFi',
    body: wifi.wifiBody({ connected: null, saved: [] }),
    overlay: k.entryPanel({
      title: 'Join Kestrel House',
      value: 'skylark-2041',
      masked: true,
      placeholder: 'Password',
      status: '',
      primary: 'Join',
      primaryHref: 'SetupLocation',
      cancelHref: 'SetupWifi',
      toggle: 'Show',
      layout: 'lower',
    }),
  });
}

module.exports = { file: 'SetupJoin', title: 'Setup: join a network', group: 'Setup', interactive: true, render };
