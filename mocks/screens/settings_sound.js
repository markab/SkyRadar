'use strict';
// Settings, Sound tab: volume, the alert cues (each with a Test button) and
// the panel's own sounds, with SigenStorPanel's quiet rule.
const k = require('../lib/kit');

/** A 24 px label with a Test button and a switch at the right. */
function cueRow(text, on) {
  return k.row(
    '<span style="font-size:24px;line-height:29px;white-space:nowrap">' + k.esc(text) + '</span>',
    '<span style="display:flex;align-items:center;gap:20px;flex:none">' +
      k.button('Test', { w: 60 }) + k.switchCtl(on, { label: text }) + '</span>',
    { h: 48 });
}

function render() {
  const left = k.card(
    k.caption('Speaker') +
    k.slider({ label: 'Volume', value: '40%', frac: 0.4 }) +
    k.divider({ margin: '8px 0 4px' }) +
    k.caption('Alerts') +
    cueRow('Military alert', true) +
    cueRow('Emergency', true) +
    k.hint('Test plays the sound at this volume. What sets an alert off is on the Alerts tab.'),
    { w: 560 });

  const right = k.card(
    k.caption('Panel') +
    k.switchRow('When it starts', true) +
    k.switchRow('Taps', false) +
    k.divider({ margin: '8px 0 4px' }) +
    k.caption('Traffic') +
    cueRow('New aircraft', false) +
    k.hint('A soft tick each time an aircraft comes on to the radar.') +
    k.spacer() +
    k.hint('All silent in the overnight hours, and while the room sensor sees nobody.'),
    { grow: true });

  return k.sheet({ active: 'Sound', body: left + right });
}

module.exports = { file: 'SettingsSound', title: 'Settings: Sound', group: 'Settings', interactive: true, render };
