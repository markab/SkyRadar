'use strict';
// Detail: an aircraft has been tapped. The scope keeps all the traffic with
// the chosen aircraft ringed; the right panel becomes its detail card.
const v = require('../lib/views');
const d = require('../lib/data');

function render() { return v.detailView({ hex: d.SELECTED_HEX, photo: 'photo' }); }

module.exports = { file: 'Detail', title: 'Aircraft detail', group: 'Radar', interactive: true, render };
