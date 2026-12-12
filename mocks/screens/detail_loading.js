'use strict';
// Detail, first second: the card is up at once from the feed's own data while
// the photo and the route are still being looked up.
const v = require('../lib/views');
const d = require('../lib/data');

function render() { return v.detailView({ hex: d.SELECTED_HEX, photo: 'loading', routeText: 'Looking up the route...' }); }

module.exports = { file: 'DetailLoading', title: 'Aircraft detail: looking up', group: 'Radar', interactive: true, render };
