'use strict';
// The radar with no network: what is left when the first-boot picker is
// cancelled, or the WiFi drops. The amber banner opens the WiFi tab.
const v = require('../lib/views');

function render() {
  return v.mainView({
    traffic: [], sweep: false, feed: 'No WiFi', feedTone: 'warning',
    empty: 'Aircraft appear here once the panel is on WiFi.',
    banner: { text: 'No WiFi. Tap to choose a network', tone: 'attention', href: 'SettingsWifiPicker' },
  });
}

module.exports = { file: 'MainNoWifi', title: 'Radar: no WiFi', group: 'Radar', interactive: true, render };
