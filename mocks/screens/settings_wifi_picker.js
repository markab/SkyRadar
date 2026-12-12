'use strict';
// Settings, WiFi tab: "Add a network" has opened the picker. Networks the
// panel already knows read "saved" in green, as on SigenStorPanel.
const k = require('../lib/kit');
const wifi = require('./settings_wifi');

const NETWORKS = [
  { ssid: 'Kestrel House', level: 4, state: 'saved' },
  { ssid: 'Kestrel House Garage', level: 3, state: 'saved' },
  { ssid: 'Hub-7HQ2KX', level: 3, state: 'password' },
  { ssid: 'Neighbour 5G', level: 2, state: 'password' },
  { ssid: 'Cafe Guest', level: 2, state: 'open' },
  { ssid: 'DIRECT-printer', level: 1, state: 'password' },
];

function render() {
  return k.sheet({
    active: 'WiFi',
    body: wifi.connectedBody(),
    overlay: k.networkPicker({
      networks: NETWORKS.map((n) => Object.assign({ href: n.state === 'saved' ? 'SettingsWifi' : 'SetupJoin' }, n)),
      status: NETWORKS.length + ' found',
      scanHref: 'SettingsWifiPicker',
      cancelHref: 'SettingsWifi',
    }),
  });
}

module.exports = { file: 'SettingsWifiPicker', title: 'Settings: add a network', group: 'Settings', interactive: true, render };
