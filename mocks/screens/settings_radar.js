'use strict';
// Settings, Radar tab: default range, units, trails and the traffic filters
// on the left; the layers drawn on the scope on the right.
const k = require('../lib/kit');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

/** A 24 px label with a segmented control at the right, on one line. */
function choiceRow(text, items, selected, size) {
  return k.row('<span style="' + f(24) + 'white-space:nowrap">' + k.esc(text) + '</span>',
    k.segmented(items, selected, { w: 400, size, style: 'flex:none;' }), { h: 58 });
}

/** A switch row on a 56 px pitch (34 px switch, 11 px of air above and below). */
function showRow(text, on) {
  return k.switchRow(text, on, { style: 'min-height:44px;' });
}

function render() {
  const left = k.card(
    k.caption('Scope') +
    k.slider({ label: 'Default range', value: '50 nm', frac: 0.3 }) +
    choiceRow('Units', ['Aviation', 'Metric', 'Imperial'], 0) +
    choiceRow('Trails', ['Off', 'Short', 'Medium', 'Long'], 1, 18) +
    k.divider({ margin: '2px 0' }) +
    k.caption('Filters') +
    k.row('<span style="' + f(24) + 'white-space:nowrap">Altitude</span>',
      '<span style="display:flex;align-items:center;gap:8px;flex:none">' + k.stepper('Ground', { w: 84, size: 18, gap: 4 }) +
      k.txt('to', 18, k.T.muted) + k.stepper('No limit', { w: 84, size: 18, gap: 4 }) + '</span>', { h: 46, gap: 8 }) +
    k.slider({ label: 'Most aircraft shown', value: '60', frac: 0.5 }),
    { w: 560, gap: 9 });

  const right = k.card(
    k.caption('Show') +
    showRow('Range rings', true) +
    showRow('Sweep', true) +
    showRow('Coastline', true) +
    showRow('Airports', true) +
    showRow('Labels', true) +
    showRow('On the ground', true) +
    k.divider({ margin: '0' }) +
    showRow('Military only', false),
    { grow: true, gap: 0, style: 'padding-top:20px;padding-bottom:12px;' });

  return k.sheet({ active: 'Radar', body: left + right });
}

module.exports = { file: 'SettingsRadar', title: 'Settings: Radar', group: 'Settings', interactive: true, render };
