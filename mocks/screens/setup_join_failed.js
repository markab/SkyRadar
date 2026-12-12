'use strict';
// First boot: the join did not work. The reason is on the status line in
// red, the password is shown for checking, and the keyboard is on its digits
// page (the pound sign takes the dollar's place there).
const k = require('../lib/kit');
const wifi = require('./settings_wifi');

function render() {
  return k.sheet({
    active: 'WiFi',
    body: wifi.wifiBody({ connected: null, saved: [] }),
    overlay: k.entryPanel({
      title: 'Join Kestrel House',
      value: 'skylark-2014',
      masked: false,
      status: 'Wrong password',
      statusTone: 'alarm',
      primary: 'Join',
      primaryHref: 'SetupLocation',
      cancelHref: 'SetupWifi',
      toggle: 'Hide',
      layout: 'digits',
    }),
  });
}

module.exports = { file: 'SetupJoinFailed', title: 'Setup: wrong password', group: 'Setup', interactive: true, render };
