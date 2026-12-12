'use strict';
// SkyRadar mock views: the radar screen and the detail card, each built once
// and used by several screen modules, so every state of a screen shares one
// layout (an alert only adds its banner, edge bar, ring and pinned row).

const k = require('./kit');
const d = require('./data');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

/** The text of the military alert banner for an aircraft. */
function alertText(ac) {
  return 'Military aircraft · ' + ac.callsign + ' ' + ac.model + ' · ' + k.fmtDist(ac.dist) + ' ' + d.compass(ac.brg);
}

/** Which detail screen an aircraft opens (the mocks carry two samples). */
function detailFor(ac) {
  return ac.military ? 'DetailMilitary' : 'Detail';
}

/**
 * The radar screen: scope on the left, list on the right. The top strip
 * (y 20 to 78) holds only the feed status at the far left and the clock at
 * the far right, so a banner never hides anything, and everything keeps
 * 20 px clear of the glass edge for the edge bar.
 * opts: {rangeNm (50), traffic (default: the sample traffic), alert (true
 * draws the military alert: ring, pinned row, banner, edge bar), banner
 * ({text, tone, href} for any other banner), feed, feedTone, sweep (true),
 * empty (text shown in place of the list)}
 */
function mainView(opts) {
  const o = opts || {};
  const range = o.rangeNm || 50;
  const traffic = o.traffic || d.traffic;
  const inRange = traffic.filter((a) => a.dist <= range);
  const mil = o.alert ? d.byHex(d.ALERT_HEX) : null;

  const ordered = mil ? [mil].concat(inRange.filter((a) => a.hex !== mil.hex)) : inRange;
  const rows = ordered.slice(0, 7).map((ac) => k.listRow(ac, { href: detailFor(ac), alert: !!mil && ac.hex === mil.hex })).join('');
  const body = inRange.length ? rows
    : '<div style="padding:28px 32px 0 20px;' + f(20) + 'color:' + k.T.muted + '">' + k.esc(o.empty || 'No aircraft within ' + range + ' nm.') + '</div>';

  const panel = k.sidePanel(
    '<div style="position:absolute;right:32px;top:32px;' + f(24) + 'color:' + k.T.muted + ';white-space:nowrap">' + d.CLOCK + '</div>' +
    '<div style="position:absolute;left:0;top:78px;width:423px;height:52px;box-sizing:border-box;padding:0 32px 0 20px;display:flex;align-items:baseline;justify-content:space-between;gap:12px;white-space:nowrap;border-bottom:1px solid ' + k.T.hairline + '">' +
      '<span style="' + f(28) + '">' + inRange.length + ' aircraft</span>' +
      '<span style="' + f(18) + 'color:' + k.T.muted + '">within ' + range + ' nm of ' + k.esc(d.HOME.label) + '</span></div>' +
    '<div style="position:absolute;left:0;top:130px;width:423px;height:426px;overflow:hidden">' + body + '</div>' +
    (inRange.length > 6 ? k.scrollBar(130, 426, 6, 150) : ''));

  let chrome = '';
  if (mil) {
    chrome = k.banner(alertText(mil), { tone: 'problem', href: detailFor(mil), icon: k.glyph(mil, { size: 28 }), maxW: k.RADAR_BANNER_W }) + k.edgeBar();
  } else if (o.banner) {
    chrome = k.banner(o.banner.text, { tone: o.banner.tone, href: o.banner.href, maxW: k.RADAR_BANNER_W });
  }

  return k.root(
    k.scopePanel({
      rangeNm: range, traffic, showSweep: o.sweep !== false, aircraftHref: detailFor,
      feed: o.feed || 'adsb.fi · 2 s', feedTone: o.feedTone,
      alertHex: mil ? mil.hex : null, alertNm: mil ? d.ALERT_NM : null,
    }) +
    panel + chrome +
    k.handle({ y: k.RADAR_HANDLE_Y }));
}

/** A full-width 56 px action button in the right panel. */
function wideButton(text, kind, href, y) {
  return k.tap(href,
    'position:absolute;left:24px;top:' + y + 'px;width:368px;height:56px;display:flex;align-items:center;justify-content:center;' +
    'border-radius:14px;background:' + (kind === 'blue' ? k.T.accent : k.T.control) + ';color:' + k.T.text + ';' + f(24) + 'white-space:nowrap;',
    k.esc(text));
}

/**
 * The detail screen: the scope keeps all the traffic with the chosen aircraft
 * ringed; the right panel is its detail card.
 * opts: {hex, photo: photo | loading | none, routeText (a muted line in place
 * of the route, e.g. while it is looked up), note (a red line in place of the
 * route: the alert context), self (this screen's file name)}
 */
function detailView(opts) {
  const o = opts || {};
  const ac = d.byHex(o.hex);
  const right = (s, size, colour) => '<div style="text-align:right;white-space:nowrap;' + f(size) + 'color:' + colour + '">' + k.esc(s) + '</div>';
  const line2 = o.note
    ? '<div style="' + f(20) + 'color:' + k.T.alarm + ';white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + k.esc(o.note) + '</div>'
    : o.routeText ? '<div style="' + f(20) + 'color:' + k.T.muted + ';white-space:nowrap">' + k.esc(o.routeText) + '</div>'
      : k.routeLine(ac);

  const panel = k.sidePanel(
    k.roundButton({ x: 20, y: 24, icon: 'back', href: 'Main', label: 'Back to the list' }) +
    k.abs(88, 24, 190, 56,
      '<div style="display:flex;align-items:center;gap:8px;' + f(28) + 'white-space:nowrap">' + k.esc(ac.callsign) + (ac.military ? k.tag('MIL') : '') + '</div>' +
      '<div style="' + f(18) + 'color:' + k.T.muted + ';white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + k.esc(ac.operator) + '</div>') +
    k.abs(282, 24, 110, 56, right(ac.reg, 24, k.T.text) + '<div style="height:5px"></div>' + right(ac.type, 18, k.T.muted)) +
    k.abs(24, 90, 368, 207, k.photoBox({ state: o.photo || 'photo', w: 368, h: 207 })) +
    k.abs(24, 305, 368, 24, '<div style="' + f(20) + 'white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + k.esc(ac.typeName) + '</div>') +
    k.abs(24, 333, 368, 24, line2) +
    k.abs(24, 367, 368, 1, '', 'background:' + k.T.hairline + ';') +
    k.abs(24, 378, 368, 108, k.aircraftStats(ac)) +
    wideButton('Track', 'blue', 'Tracking', 500));

  return k.root(
    k.scopePanel({ rangeNm: 50, selectedHex: ac.hex, aircraftHref: detailFor }) +
    panel +
    k.handle({ y: k.RADAR_HANDLE_Y }));
}

module.exports = { alertText, detailFor, mainView, detailView, wideButton };
