'use strict';
// Alert: the moment a military aircraft comes inside the alert range. It is
// the main screen, unmoved, plus the red banner capsule, the edge bar in its
// bright state, the alert range ring, the aircraft ringed on the scope and
// its row pinned to the top of the list.
const v = require('../lib/views');

function render() { return v.mainView({ alert: true }); }

module.exports = { file: 'Alert', title: 'Military aircraft alert', group: 'Radar', interactive: true, render };
