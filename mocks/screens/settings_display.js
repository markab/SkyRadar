'use strict';
// Settings, Display tab: SigenStorPanel's Display page, plus a Time zone row
// (SkyRadar has no plant reading to take the zone from). The body is the same
// 420 px band as every other tab, so the amber restart bar has room below it.
const k = require('../lib/kit');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

/** The two cards. opts: {upsideDown, zoneHref} */
function body(opts) {
  const o = opts || {};
  // A 56 px row: name on the left, the blue value and a chevron on the right.
  const zone = k.tap(o.zoneHref || 'SettingsTimeZone',
    'display:flex;align-items:center;justify-content:space-between;gap:16px;width:100%;height:56px;margin:-5px 0;padding:0;text-align:left;color:' + k.T.text + ';',
    '<span style="' + f(24) + 'white-space:nowrap">Time zone</span>' +
    '<span style="display:flex;align-items:center;gap:6px;white-space:nowrap;' + f(24) + 'color:' + k.T.accent + '">London' +
    k.chevron('right', 22, k.T.accent) + '</span>',
    'Time zone, London');

  const left = k.card(
    k.caption('Brightness') +
    k.slider({ label: 'In use', value: '80%', frac: 0.8 }) +
    k.slider({ label: 'Dimmed', value: '20%', frac: 0.2 }) +
    k.slider({ label: 'Dim after', value: '1 min', frac: 0.43 }) +
    k.divider({ margin: '0' }) +
    k.row(k.caption('Room sensor'), k.txt('Someone here, 1.4 m away', 18, k.T.muted, { style: 'white-space:nowrap;' })) +
    k.slider({ label: 'Off when empty for', value: '5 min', frac: 0.43 }) +
    k.divider({ margin: '0' }) +
    zone,
    { w: 560, gap: 10 });

  const right = k.card(
    k.caption('Overnight') +
    k.switchRow('Backlight off', true) +
    k.stepperRow('From', '22:30') +
    k.stepperRow('Until', '06:30') +
    k.hint('A touch lights it again for a while.') +
    k.divider() +
    k.caption('Mounting') +
    k.switchRow('Upside down', !!o.upsideDown) +
    k.hint('For hanging it with the cable at the top.'),
    { grow: true, gap: 11 });
  return left + right;
}

function render() { return k.sheet({ active: 'Display', body: body() }); }

module.exports = { file: 'SettingsDisplay', title: 'Settings: Display', group: 'Settings', interactive: true, render, body };
