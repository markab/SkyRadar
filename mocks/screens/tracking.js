'use strict';
// Tracking: only the tracked aircraft is drawn, with its whole track line;
// the right panel shows live readings and the altitude profile.
const k = require('../lib/kit');
const d = require('../lib/data');

const RANGE = 25; // what auto range settles on for an aircraft 17 nm away
const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

function render() {
  const ac = d.byHex(d.TRACKED_HEX);
  const px = (pt) => d.project(pt, d.HOME, RANGE, k.SCOPE.r, k.SCOPE.cx, k.SCOPE.cy);
  // The track as received: it begins as the aircraft climbs away from its
  // departure airport, just west of the airport marker.
  let hist = d.history(ac, 30);
  if (ac.route) {
    const ox = px(ac.route.from).x;
    const cut = hist.findIndex((p) => px(p).x < ox - 12);
    if (cut > 0 && cut < hist.length - 2) hist = hist.slice(cut);
  }
  const others = d.traffic.length - 1;

  let flown = 0;
  for (let i = 1; i < hist.length; i++) flown += d.haversineNm(hist[i - 1], hist[i]);
  const mins = Math.max(1, Math.round(hist[0].ago / 60));

  // Direction hints for the ends of the route that are off the scope.
  const hints = [];
  if (ac.route) {
    for (const ap of [ac.route.from, ac.route.to]) {
      const dist = d.haversineNm(d.HOME, ap);
      if (dist > RANGE) hints.push({ brg: d.bearingDeg(ac, ap), label: ap.iata + ' ' + k.fmtInt(d.haversineNm(ac, ap)) + ' nm' });
    }
  }

  // The same six readings as the detail card, a size larger, all in white:
  // the dart, the track line and the profile carry the altitude colour.
  const vsLevel = Math.abs(ac.vs) < 150;
  const stats = k.statGrid([
    k.statCell('Alt', k.fmtInt(ac.alt), { unit: 'ft', size: 28 }),
    k.statCell('Speed', k.fmtInt(ac.gs), { unit: 'kt', size: 28 }),
    k.statCell('V/S', vsLevel ? 'Level' : (ac.vs > 0 ? '+' : '-') + k.fmtInt(Math.abs(ac.vs)), { unit: vsLevel ? '' : 'fpm', size: 28 }),
    k.statCell('Heading', k.fmtBrg(ac.track), { size: 28 }),
    k.statCell('Squawk', ac.squawk, { size: 28 }),
    k.statCell('Distance', k.fmtDist(ac.dist).replace(' nm', ''), { unit: 'nm ' + d.compass(ac.brg), size: 28 }),
  ], { gap: '16px 12px' });

  const detailsLink = '<a href="' + k.link('Detail') + '" style="position:absolute;left:280px;top:24px;width:112px;height:56px;display:flex;align-items:center;justify-content:flex-end;gap:6px;' + f(20) + 'color:' + k.T.accent + ';text-decoration:none">Details' + k.chevron('right', 16, k.T.accent) + '</a>';

  const panel = k.sidePanel(
    '<div style="position:absolute;left:24px;top:22px;display:flex;align-items:center;gap:12px;white-space:nowrap">' +
      '<span style="' + f(28) + '">' + k.esc(ac.callsign) + '</span>' +
      '<span style="display:inline-block;padding:2px 10px;border-radius:12px;background:' + k.T.accent + ';color:' + k.T.text + ';font-size:14px;line-height:20px;letter-spacing:1px">TRACKING</span></div>' +
    '<div style="position:absolute;left:24px;top:58px;width:250px;' + f(18) + 'color:' + k.T.muted + ';white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + k.esc(ac.operator + ' · ' + ac.type) + '</div>' +
    detailsLink +
    k.abs(0, 92, 423, 1, '', 'background:' + k.T.hairline + ';') +
    k.abs(24, 106, 368, 24, k.routeLine(ac)) +
    k.abs(24, 144, 368, 120, stats) +
    k.abs(24, 278, 368, 1, '', 'background:' + k.T.hairline + ';') +
    k.abs(24, 290, 368, 22,
      '<div style="display:flex;justify-content:space-between;align-items:baseline;white-space:nowrap">' + k.caption('Altitude') +
      k.txt('Tracked ' + mins + ' min · ' + Math.round(flown) + ' nm flown', 14, k.T.muted) + '</div>') +
    k.abs(24, 318, 368, 84, k.altProfile(hist, { w: 368, h: 84 })) +
    k.abs(24, 412, 368, 56, k.switchRow('Auto range', true, { style: 'height:56px;' })) +
    k.tap('Main',
      'position:absolute;left:24px;top:484px;width:368px;height:56px;display:flex;align-items:center;justify-content:center;' +
      'border-radius:14px;background:' + k.T.control + ';color:' + k.T.text + ';' + f(24) + 'white-space:nowrap;',
      'Stop tracking'));

  return k.root(
    k.scopePanel({
      rangeNm: RANGE, onlyHex: ac.hex, trackLine: hist, hints,
      rangeSub: 'Auto', feed: 'adsb.fi · 2 s',
      note: others + ' others hidden',
    }) +
    panel +
    k.handle({ y: k.RADAR_HANDLE_Y }));
}

module.exports = { file: 'Tracking', title: 'Tracking an aircraft', group: 'Radar', interactive: true, render };
