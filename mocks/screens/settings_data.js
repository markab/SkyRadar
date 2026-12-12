'use strict';
// Settings, Data tab: where Home is, which ADS-B feed to read and how often,
// and the state of the route and photo lookups.
const k = require('../lib/kit');
const d = require('../lib/data');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

/** A 56 px row that opens the signed keypad: name left, blue value and chevron right. */
function coordRow(name, value, href) {
  return k.tap(href,
    'display:flex;align-items:center;justify-content:space-between;gap:16px;width:100%;height:56px;padding:0;text-align:left;color:' + k.T.text + ';',
    '<span style="' + f(24) + 'white-space:nowrap">' + k.esc(name) + '</span>' +
    '<span style="display:flex;align-items:center;gap:6px;white-space:nowrap;' + f(24) + 'color:' + k.T.accent + '">' + k.esc(value) +
    k.chevron('right', 22, k.T.accent) + '</span>',
    name + ', ' + value);
}

/** A lookup source: what it gives and who gives it, with a status dot at the right. */
function lookupRow(name, host, text, tone) {
  return '<div style="display:flex;align-items:center;justify-content:space-between;gap:12px">' +
    '<div style="min-width:0"><div style="' + f(20) + 'white-space:nowrap">' + k.esc(name) + '</div>' +
    '<div style="' + f(18) + 'color:' + k.T.muted + ';white-space:nowrap">' + k.esc(host) + '</div></div>' +
    k.status(text, tone) + '</div>';
}

function body() {
  const left = k.card(
    k.caption('Home location') +
    '<div style="margin:-6px 0">' +
    coordRow('Latitude', k.fmtCoord(d.HOME.lat, 'lat'), 'SettingsDataKeypad') +
    coordRow('Longitude', k.fmtCoord(d.HOME.lon, 'lon'), 'SettingsDataKeypad') + '</div>' +
    k.hint('The centre of the radar. Kept on this device and sent only to the feed, to ask for the aircraft near it.') +
    k.divider() +
    k.caption('Feed') +
    k.segmented(['adsb.fi', 'adsb.lol', 'Automatic'], 0) +
    k.hint('Automatic reads adsb.fi and moves to adsb.lol when it cannot be reached.'),
    { w: 560, gap: 11 });

  const reading = k.card(
    k.caption('Reading') +
    k.slider({ label: 'Refresh every', value: '5 s', frac: 3 / 28 }) +
    '<div style="height:2px"></div>' +
    k.kv('Last reading', '2 s ago') +
    k.kv('Failures in a row', '0'),
    { gap: 8, style: 'flex:1 1 0;' });

  const lookups = k.card(
    k.caption('Lookups') +
    lookupRow('Routes', 'adsbdb.com', 'Working', 'good') +
    lookupRow('Photos', 'planespotters.net', 'Working', 'good') +
    k.hint('Asked when you open an aircraft.'),
    { gap: 8 });

  return left + k.column(reading + lookups, { grow: true });
}

function render() { return k.sheet({ active: 'Data', body: body() }); }

module.exports = { file: 'SettingsData', title: 'Settings: Data', group: 'Settings', interactive: true, render, body };
