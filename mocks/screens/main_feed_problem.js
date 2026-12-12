'use strict';
// The radar when the feed stops answering: the last traffic stays up, the
// feed status turns red and counts, and a red banner opens the Data tab.
const v = require('../lib/views');

function render() {
  return v.mainView({
    sweep: false, feed: 'adsb.fi · 48 s', feedTone: 'alarm',
    banner: { text: 'Cannot reach adsb.fi', tone: 'problem', href: 'SettingsData' },
  });
}

module.exports = { file: 'MainFeedProblem', title: 'Radar: feed problem', group: 'Radar', interactive: true, render };
