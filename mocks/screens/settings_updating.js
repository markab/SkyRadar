'use strict';
// The full-screen install overlay, as on SigenStorPanel: title, a 560x12
// progress bar, the percentage and one line of advice. Nothing can be tapped.
const k = require('../lib/kit');
const device = require('./settings_device');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

function render() {
  const pct = 42;
  return k.root(
    '<div style="position:absolute;left:0;top:0;width:1024px;height:600px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:24px;background:' + k.T.sheet + '">' +
    '<div style="' + f(32) + 'white-space:nowrap">Updating to ' + device.NEXT + '</div>' +
    '<div role="progressbar" aria-label="Update progress" aria-valuetext="' + pct + '%" style="width:560px;height:12px;border-radius:6px;overflow:hidden;background:' + k.T.control + '">' +
      '<div style="width:' + pct + '%;height:12px;border-radius:6px;background:' + k.T.accent + '"></div></div>' +
    '<div style="' + f(24) + '">' + pct + '%</div>' +
    '<div style="' + f(18) + 'color:' + k.T.muted + ';white-space:nowrap">Keep the panel switched on. It restarts by itself when this is done.</div>' +
    '</div>');
}

module.exports = { file: 'SettingsUpdating', title: 'Settings: installing an update', group: 'Settings', interactive: false, render };
