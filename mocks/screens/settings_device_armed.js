'use strict';
// Settings, Device tab: a tap-twice button in its armed state. The first tap
// on Restart turns it red and asks; a second tap within a few seconds does it.
const k = require('../lib/kit');
const device = require('./settings_device');

function render() { return k.sheet({ active: 'Device', body: device.body({ restart: 'armed' }) }); }

module.exports = { file: 'SettingsDeviceArmed', title: 'Settings: Device, Restart armed', group: 'Settings', interactive: true, render };
