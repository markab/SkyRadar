'use strict';
// Settings, WiFi tab: SigenStorPanel's WiFi page. The connected network on the
// left, the saved networks (up to five) and "Add a network" on the right.
const k = require('../lib/kit');

const f = (px) => 'font-size:' + px + 'px;line-height:' + k.LH[px] + 'px;';

/** One saved network: bars, SSID with its state under it, and Forget. */
function savedRow(net) {
  const tone = net.state === 'connected' ? k.T.good : k.T.muted;
  return '<div style="display:flex;align-items:center;gap:12px;min-height:48px">' +
    k.signalBars(net.level, net.state === 'out of range' ? { colour: k.T.muted } : null) +
    '<div style="flex:1 1 0;min-width:0">' +
    '<div style="' + f(20) + 'white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + k.esc(net.ssid) + '</div>' +
    '<div style="' + f(18) + 'margin-top:-2px;color:' + tone + '">' + k.esc(net.state) + '</div></div>' +
    k.confirmButton('Forget', { state: net.armed ? 'armed' : 'idle', armed: 'Forget?' }) + '</div>';
}

/**
 * The two cards of the WiFi page. opts: {connected: {ssid, level, signal, ip,
 * channel} or null, saved: [{ssid, level, state}], addHref}. The setup
 * screens draw the same page, empty, behind their modals.
 */
function wifiBody(opts) {
  const o = opts || {};
  const c = o.connected;
  const left = k.card(
    k.caption('Connected to') +
    '<div style="display:flex;align-items:center;gap:14px;margin-top:-2px">' +
    (c ? k.signalBars(c.level) : '') +
    '<span style="' + f(32) + 'white-space:nowrap;overflow:hidden;text-overflow:ellipsis;color:' + (c ? k.T.text : k.T.muted) + '">' + k.esc(c ? c.ssid : 'Not connected') + '</span></div>' +
    k.divider() +
    k.kv('Signal', c ? c.signal : '--') +
    k.kv('IP address', c ? c.ip : '--') +
    k.kv('Channel', c ? c.channel : '--') +
    k.spacer() +
    k.hint('With more than one saved network in range, the panel joins the strongest.'),
    { w: 420 });

  const saved = o.saved || [];
  const right = k.card(
    k.caption('Saved networks') +
    (saved.length ? saved.map(savedRow).join('') : k.hint('None yet.')) +
    k.spacer() +
    '<div style="display:flex">' + k.button('Add a network', { kind: 'blue', href: o.addHref }) + '</div>' +
    k.hint('Pick a network and type its password here. Up to five are remembered.'),
    { grow: true });
  return left + right;
}

/** The WiFi page with the panel on its network. */
function connectedBody() {
  return wifiBody({
    connected: { ssid: 'Kestrel House', level: 3, signal: 'Good, -58 dBm', ip: '192.168.1.100', channel: '6' },
    saved: [
      { ssid: 'Kestrel House', level: 3, state: 'connected' },
      { ssid: 'Kestrel House Garage', level: 1, state: 'in range' },
      { ssid: 'Holiday cottage', level: 0, state: 'out of range' },
    ],
    addHref: 'SettingsWifiPicker',
  });
}

function render() { return k.sheet({ active: 'WiFi', body: connectedBody() }); }

module.exports = { file: 'SettingsWifi', title: 'Settings: WiFi', group: 'Settings', interactive: true, render, wifiBody, connectedBody };
