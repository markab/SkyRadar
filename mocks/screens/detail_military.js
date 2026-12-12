'use strict';
// Detail of the military aircraft, as reached from the alert banner or its
// pinned row: MIL tag, no route, no photo, and the alert range in words.
const v = require('../lib/views');
const d = require('../lib/data');

function render() {
  return v.detailView({ hex: d.ALERT_HEX, photo: 'none', note: 'Inside your ' + d.ALERT_NM + ' nm alert range' });
}

module.exports = { file: 'DetailMilitary', title: 'Aircraft detail: military', group: 'Radar', interactive: true, render };
