'use strict';
// Settings, Device tab: "About and credits", a modal in the style of
// SigenStorPanel's crash details. It carries the attribution each data
// source asks for and the terms the panel is used under.
const k = require('../lib/kit');
const device = require('./settings_device');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

const CREDITS = [
  ['adsb.fi', 'Live aircraft positions'],
  ['adsb.lol', 'Live aircraft positions, second feed'],
  ['adsbdb.com', 'Routes and aircraft details'],
  ['planespotters.net', 'Photographs, each credited to its photographer'],
  ['Natural Earth', 'Coastline'],
  ['OurAirports', 'Airport positions and codes'],
];

function render() {
  const rows = CREDITS.map((c) =>
    '<div style="display:flex;gap:16px;' + f(20) + 'white-space:nowrap"><span style="width:210px;flex:none">' + k.esc(c[0]) + '</span>' +
    '<span style="color:' + k.T.muted + ';overflow:hidden;text-overflow:ellipsis">' + k.esc(c[1]) + '</span></div>').join('');
  const overlay = k.modal(
    k.row(k.caption('About and credits'), k.txt('SkyRadar 0.1.0', 18, k.T.muted)) +
    '<div style="display:flex;flex-direction:column;gap:8px">' + rows + '</div>' +
    k.divider() +
    k.hint('For personal, non-commercial use. The feeds are run by volunteers and shared freely: please keep the refresh time sensible. Positions come from aircraft transponders and can be late or wrong, so never use this panel for navigation.') +
    '<div style="display:flex;justify-content:flex-end">' + k.button('Close', { href: 'SettingsDevice' }) + '</div>',
    { w: 820, gap: 14 });
  return k.sheet({ active: 'Device', body: device.body(), overlay });
}

module.exports = { file: 'SettingsAbout', title: 'Settings: About and credits', group: 'Settings', interactive: true, render };
