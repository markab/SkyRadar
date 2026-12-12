'use strict';
// Settings, Alerts tab: the military aircraft alert, the emergency squawk
// alert and the watch list (a later phase).
const k = require('../lib/kit');
const d = require('../lib/data');

function render() {
  const left = k.card(
    k.caption('Military aircraft') +
    k.switchRow('Alert when one is near', true) +
    k.slider({ label: 'Within', value: d.ALERT_NM + ' nm', frac: 0.31 }) +
    k.hint('Slide to the end for anywhere on the radar.') +
    k.row('<span style="font-size:24px;line-height:29px;white-space:nowrap">Repeat</span>',
      k.segmented(['Once', '5 min', '15 min', '30 min'], 0, { w: 400, size: 18, style: 'flex:none;' }), { h: 58 }) +
    k.hint('Once is one alert for each aircraft.') +
    k.divider() +
    k.switchRow('Wake the screen', true) +
    k.hint('Lights the backlight for an alert, even overnight.'),
    { w: 560, gap: 11 });

  const right = k.card(
    k.caption('Emergency squawk') +
    k.switchRow('Alert when seen', true) +
    k.hint('Squawk 7500, 7600 or 7700, anywhere on the radar.') +
    k.divider() +
    k.caption('Watch list') +
    k.row('<span style="font-size:24px;line-height:29px;white-space:nowrap;color:' + k.T.muted + '">Chosen aircraft</span>',
      k.pill('Later', k.T.muted), { h: 34 }) +
    k.hint('Alerts for callsigns and registrations you choose will come in a later version.') +
    k.spacer() +
    k.hint('The sounds are on the Sound tab.'),
    { grow: true });

  return k.sheet({ active: 'Alerts', body: left + right });
}

module.exports = { file: 'SettingsAlerts', title: 'Settings: Alerts', group: 'Settings', interactive: true, render };
