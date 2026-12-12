'use strict';
// Settings, Display tab after "Upside down" has been changed: the amber
// "Restart to apply" bar sits under the 420 px card band, as on SigenStorPanel.
const k = require('../lib/kit');
const display = require('./settings_display');

function render() {
  return k.sheet({ active: 'Display', body: display.body({ upsideDown: true }), restart: 'Restart to apply: mounting', restartHref: 'Main' });
}

module.exports = { file: 'SettingsDisplayRestart', title: 'Settings: Display, restart to apply', group: 'Settings', interactive: true, render };
