'use strict';
// Main: the radar scope with the list of aircraft, nearest first.
const v = require('../lib/views');

function render() { return v.mainView(); }

module.exports = { file: 'Main', title: 'Radar', group: 'Radar', interactive: true, render };
