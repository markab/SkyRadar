'use strict';
// Settings, Device tab: SigenStorPanel's Device page (performance, firmware,
// on the network) with "Last reading" pointed at the ADS-B feed, plus an
// "About" button that opens the credits.
const k = require('../lib/kit');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';
const NEXT = '0.2.0';

/**
 * The cards. opts: {update: uptodate | available | armed, restart: idle | armed}
 * The firmware card keeps SigenStorPanel's order: version, status line,
 * "Check automatically" (off by default), then the buttons, where a blue
 * Install joins Check now while an update is on offer.
 */
function body(opts) {
  const o = opts || {};
  const available = o.update === 'available' || o.update === 'armed';
  const perf = [
    ['Last redraw', '4 ms'],
    ['Frames last second', '30'],
    ['Internal RAM free', '388 KB'],
    ['Largest free block', '176 KB, low 92 KB'],
    ['PSRAM free', '27.6 MB of 32.0 MB'],
    ['LVGL memory', '62% of 1024 KB'],
    ['Uptime', '3 h 12 min'],
    ['Last restart', 'power on'],
    ['WiFi signal', '-58 dBm'],
    ['Last reading', '2 s ago'],
    ['Failures in a row', '0'],
  ];
  const left = k.card(
    k.caption('Performance', { style: 'margin-bottom:4px;' }) +
    perf.map((r) => k.kv(r[0], r[1], { lh: 22 })).join('') +
    k.spacer() +
    '<div style="display:flex;gap:10px">' + k.confirmButton('Restart', { state: o.restart, armed: 'Restart now?' }) + k.button('Crash details') +
    k.button('About', { href: 'SettingsAbout' }) + '</div>',
    { w: 520, gap: 4 });

  const firmware = k.card(
    k.caption('Firmware') +
    '<div><div style="' + f(24) + 'white-space:nowrap">Version 0.1.0</div>' +
    '<div style="' + f(18) + 'margin-top:2px;color:' + (available ? k.T.good : k.T.muted) + ';white-space:nowrap">' + (available ? 'Version ' + NEXT + ' is available' : 'Up to date') + '</div></div>' +
    k.switchRow('Check automatically', false, { size: 20 }) +
    '<div style="display:flex;gap:10px">' + k.button('Check now') +
    (available ? (o.update === 'armed' ? k.button('Install now?', { kind: 'red', href: 'SettingsUpdating' }) : k.button('Install', { kind: 'blue', href: 'SettingsUpdating' })) : '') + '</div>',
    { gap: 8 });

  const network = k.card(
    k.caption('On the network') +
    k.row('<span style="' + f(20) + 'color:' + k.T.accent + ';white-space:nowrap">skyradar.local</span>', k.button('Rename', { style: 'padding:6px 22px;' })) +
    '<div style="' + f(20) + 'color:' + k.T.accent + ';white-space:nowrap">192.168.1.100</div>' +
    '<div style="' + f(20) + 'color:' + k.T.accent + ';white-space:nowrap">MAC 02:00:00:5A:1D:C4</div>',
    { gap: 6, style: 'flex:1 1 0;' });

  return left + k.column(firmware + network, { grow: true });
}

function render() { return k.sheet({ active: 'Device', body: body() }); }

module.exports = { file: 'SettingsDevice', title: 'Settings: Device', group: 'Settings', interactive: true, render, body, NEXT };
