'use strict';
// Tracking has ended by itself: the aircraft left coverage, so the radar is
// back with all the traffic and a grey banner says why.
const v = require('../lib/views');
const d = require('../lib/data');

function render() {
  const gone = d.byHex(d.TRACKED_HEX);
  return v.mainView({
    traffic: d.traffic.filter((a) => a.hex !== gone.hex),
    banner: { text: gone.callsign + ' left coverage · tracking stopped', tone: 'info' },
  });
}

module.exports = { file: 'TrackingLost', title: 'Tracking ended', group: 'Radar', interactive: true, render };
