'use strict';
// Settings, Display tab: the time zone list, a modal in the style of
// SigenStorPanel's pick-lists. Tapping a row chooses it and closes the list.
const k = require('../lib/kit');
const display = require('./settings_display');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

const ZONES = [
  ['London', 'GMT, BST in summer', true],
  ['Dublin', 'GMT, IST in summer'],
  ['Lisbon', 'WET, WEST in summer'],
  ['Paris, Berlin, Madrid', 'CET, CEST in summer'],
  ['Athens, Helsinki', 'EET, EEST in summer'],
  ['Reykjavik', 'GMT all year'],
];

function zoneRow(z) {
  return k.tap('SettingsDisplay',
    'display:flex;align-items:center;gap:16px;flex:none;width:100%;height:56px;padding:0 12px;border-radius:12px;text-align:left;background:' + (z[2] ? k.T.control : 'transparent') + ';color:' + k.T.text + ';',
    '<span style="flex:1 1 0;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;' + f(24) + '">' + k.esc(z[0]) + '</span>' +
    '<span style="' + f(18) + 'white-space:nowrap;color:' + (z[2] ? k.T.good : k.T.muted) + '">' + k.esc(z[2] ? 'chosen' : z[1]) + '</span>');
}

function render() {
  const overlay = k.modal(
    k.row(k.caption('Time zone'), k.txt('14:32 in London', 18, k.T.muted)) +
    '<div style="position:relative;flex:1 1 0;min-height:0;overflow:hidden;display:flex;flex-direction:column;gap:4px">' + ZONES.map(zoneRow).join('') +
    '<div style="position:absolute;right:0;top:4px;width:4px;height:150px;border-radius:2px;background:' + k.T.control + '"></div></div>' +
    k.row(k.hint('Sets the clock and the overnight hours.'), k.button('Cancel', { href: 'SettingsDisplay' })),
    { w: 640, h: 540 });
  return k.sheet({ active: 'Display', body: display.body(), overlay });
}

module.exports = { file: 'SettingsTimeZone', title: 'Settings: time zone list', group: 'Settings', interactive: true, render };
