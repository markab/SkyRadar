'use strict';
// Settings, Device tab with an update on offer: the status line turns green,
// a blue Install joins Check now (tap twice: it asks "Install now?" first),
// and the Device tab carries a green dot.
const k = require('../lib/kit');
const device = require('./settings_device');

function render() { return k.sheet({ active: 'Device', updateDot: true, body: device.body({ update: 'available' }) }); }

module.exports = { file: 'SettingsDeviceUpdate', title: 'Settings: Device, update available', group: 'Settings', interactive: true, render };
