'use strict';
// First boot: no saved network, so the sheet opens on the WiFi page with the
// "CHOOSE A NETWORK" picker up, exactly as SigenStorPanel does. Cancel leaves
// the radar with its amber "No WiFi" banner.
const k = require('../lib/kit');
const wifi = require('./settings_wifi');

const NETWORKS = [
  { ssid: 'Kestrel House', level: 4, state: 'password' },
  { ssid: 'Kestrel House Garage', level: 3, state: 'password' },
  { ssid: 'Hub-7HQ2KX', level: 3, state: 'password' },
  { ssid: 'Neighbour 5G', level: 2, state: 'password' },
  { ssid: 'Cafe Guest', level: 2, state: 'open' },
  { ssid: 'DIRECT-printer', level: 1, state: 'password' },
];

function render() {
  return k.sheet({
    active: 'WiFi',
    body: wifi.wifiBody({ connected: null, saved: [] }),
    overlay: k.networkPicker({
      networks: NETWORKS.map((n) => Object.assign({ href: 'SetupJoin' }, n)),
      status: NETWORKS.length + ' found',
      scanHref: 'SetupWifi',
      cancelHref: 'MainNoWifi',
    }),
  });
}

module.exports = { file: 'SetupWifi', title: 'Setup: choose a network', group: 'Setup', interactive: true, render, NETWORKS };
