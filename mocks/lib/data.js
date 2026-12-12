'use strict';
// SkyRadar mock data. Everything here is plausible fiction: the home position,
// the traffic, the registrations and the track histories are invented for the
// screen mock-ups. The coastline and airport positions are hand-authored
// approximations, good enough to read as southern England and the Channel.

const RAD = Math.PI / 180;
const NM_PER_RAD = 3440.065; // mean Earth radius in nautical miles

// ---------------------------------------------------------------- geo helpers

/** Great-circle distance in nautical miles between two {lat, lon} points. */
function haversineNm(a, b) {
  const dLat = (b.lat - a.lat) * RAD;
  const dLon = (b.lon - a.lon) * RAD;
  const s = Math.sin(dLat / 2) ** 2 +
    Math.cos(a.lat * RAD) * Math.cos(b.lat * RAD) * Math.sin(dLon / 2) ** 2;
  return 2 * NM_PER_RAD * Math.asin(Math.min(1, Math.sqrt(s)));
}

/** Initial bearing in degrees true (0..360) from a to b. */
function bearingDeg(a, b) {
  const p1 = a.lat * RAD, p2 = b.lat * RAD, dl = (b.lon - a.lon) * RAD;
  const y = Math.sin(dl) * Math.cos(p2);
  const x = Math.cos(p1) * Math.sin(p2) - Math.sin(p1) * Math.cos(p2) * Math.cos(dl);
  return (Math.atan2(y, x) / RAD + 360) % 360;
}

/** The point reached from `from` on bearing `brg` (degrees true) after `nm`. */
function destination(from, brg, nm) {
  const d = nm / NM_PER_RAD, t = brg * RAD, p1 = from.lat * RAD, l1 = from.lon * RAD;
  const p2 = Math.asin(Math.sin(p1) * Math.cos(d) + Math.cos(p1) * Math.sin(d) * Math.cos(t));
  const l2 = l1 + Math.atan2(Math.sin(t) * Math.sin(d) * Math.cos(p1),
    Math.cos(d) - Math.sin(p1) * Math.sin(p2));
  return { lat: p2 / RAD, lon: l2 / RAD };
}

/**
 * North-up polar projection (azimuthal equidistant about `home`).
 * Returns pixel {x, y} plus {dist (nm), brg (degrees)}; `radiusPx` is the
 * pixel radius that `rangeNm` maps to, (cx, cy) the pixel centre.
 */
function project(pt, home, rangeNm, radiusPx, cx, cy) {
  const dist = haversineNm(home, pt);
  const brg = bearingDeg(home, pt);
  const r = (dist / rangeNm) * radiusPx;
  return { x: cx + r * Math.sin(brg * RAD), y: cy - r * Math.cos(brg * RAD), dist, brg };
}

const COMPASS8 = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];
/** Eight-point compass word for a bearing: 47 -> "NE". */
function compass(brg) {
  return COMPASS8[Math.round((((brg % 360) + 360) % 360) / 45) % 8];
}

// ------------------------------------------------------------------- the home

const HOME = { lat: 51.2, lon: -0.8, label: 'Home' };

// ------------------------------------------------------------------- airports

// iata, city (as shown in route lines), lat, lon. `map: true` airports are
// drawn on the scope; the rest only appear in route text.
const AIRPORTS = {
  LHR: { iata: 'LHR', city: 'London', name: 'Heathrow', lat: 51.47, lon: -0.454, map: true },
  LGW: { iata: 'LGW', city: 'London', name: 'Gatwick', lat: 51.148, lon: -0.19, map: true },
  LTN: { iata: 'LTN', city: 'London', name: 'Luton', lat: 51.875, lon: -0.368, map: true },
  STN: { iata: 'STN', city: 'London', name: 'Stansted', lat: 51.885, lon: 0.235, map: true },
  LCY: { iata: 'LCY', city: 'London', name: 'London City', lat: 51.505, lon: 0.055, map: true },
  SEN: { iata: 'SEN', city: 'Southend', name: 'Southend', lat: 51.571, lon: 0.696, map: true },
  SOU: { iata: 'SOU', city: 'Southampton', name: 'Southampton', lat: 50.95, lon: -1.357, map: true },
  BOH: { iata: 'BOH', city: 'Bournemouth', name: 'Bournemouth', lat: 50.78, lon: -1.842, map: true },
  FAB: { iata: 'FAB', city: 'Farnborough', name: 'Farnborough', lat: 51.276, lon: -0.776, map: true },
  BZZ: { iata: 'BZZ', city: 'Brize Norton', name: 'Brize Norton', lat: 51.75, lon: -1.584, map: true },
  BRS: { iata: 'BRS', city: 'Bristol', name: 'Bristol', lat: 51.383, lon: -2.719, map: true },
  CWL: { iata: 'CWL', city: 'Cardiff', name: 'Cardiff', lat: 51.397, lon: -3.343, map: true },
  EXT: { iata: 'EXT', city: 'Exeter', name: 'Exeter', lat: 50.734, lon: -3.414, map: true },
  BHX: { iata: 'BHX', city: 'Birmingham', name: 'Birmingham', lat: 52.454, lon: -1.748, map: true },
  NWI: { iata: 'NWI', city: 'Norwich', name: 'Norwich', lat: 52.676, lon: 1.283, map: true },
  JER: { iata: 'JER', city: 'Jersey', name: 'Jersey', lat: 49.208, lon: -2.195, map: true },
  CDG: { iata: 'CDG', city: 'Paris', name: 'Charles de Gaulle', lat: 49.01, lon: 2.548, map: true },
  // Route ends only
  JFK: { iata: 'JFK', city: 'New York', lat: 40.64, lon: -73.779 },
  SFO: { iata: 'SFO', city: 'San Francisco', lat: 37.619, lon: -122.375 },
  DFW: { iata: 'DFW', city: 'Dallas', lat: 32.897, lon: -97.038 },
  DXB: { iata: 'DXB', city: 'Dubai', lat: 25.253, lon: 55.364 },
  FRA: { iata: 'FRA', city: 'Frankfurt', lat: 50.033, lon: 8.571 },
  AMS: { iata: 'AMS', city: 'Amsterdam', lat: 52.309, lon: 4.764 },
  DUB: { iata: 'DUB', city: 'Dublin', lat: 53.421, lon: -6.27 },
  LIS: { iata: 'LIS', city: 'Lisbon', lat: 38.774, lon: -9.134 },
  AGP: { iata: 'AGP', city: 'Malaga', lat: 36.675, lon: -4.499 },
  PMI: { iata: 'PMI', city: 'Palma', lat: 39.552, lon: 2.739 },
  TFS: { iata: 'TFS', city: 'Tenerife', lat: 28.044, lon: -16.572 },
  NCE: { iata: 'NCE', city: 'Nice', lat: 43.658, lon: 7.216 },
  BUD: { iata: 'BUD', city: 'Budapest', lat: 47.437, lon: 19.256 },
  EDI: { iata: 'EDI', city: 'Edinburgh', lat: 55.95, lon: -3.373 },
  GLA: { iata: 'GLA', city: 'Glasgow', lat: 55.872, lon: -4.433 },
  MAN: { iata: 'MAN', city: 'Manchester', lat: 53.354, lon: -2.275 },
};

// ------------------------------------------------------------------ coastline

// Hand-drawn approximations as [lat, lon] pairs. Open polylines unless the
// first and last points coincide.
const COASTLINE = [
  { name: 'England, south and east coasts', points: [
    [50.07, -5.71], [49.96, -5.2], [50.15, -5.05], [50.33, -4.75], [50.36, -4.14],
    [50.22, -3.64], [50.4, -3.5], [50.61, -3.41], [50.72, -2.94], [50.66, -2.6],
    [50.51, -2.46], [50.61, -2.45], [50.62, -2.25], [50.58, -2.06], [50.61, -1.95],
    [50.68, -1.95], [50.72, -1.87], [50.71, -1.75], [50.72, -1.59], [50.75, -1.53],
    [50.79, -1.4], [50.82, -1.32], [50.9, -1.41], [50.85, -1.3], [50.8, -1.2],
    [50.78, -1.1], [50.83, -1.03], [50.78, -0.95], [50.72, -0.79], [50.78, -0.67],
    [50.8, -0.54], [50.81, -0.37], [50.82, -0.14], [50.78, 0.05], [50.74, 0.25],
    [50.77, 0.3], [50.84, 0.47], [50.85, 0.58], [50.93, 0.77], [50.91, 0.97],
    [51.07, 1.09], [51.08, 1.19], [51.13, 1.33], [51.22, 1.4], [51.33, 1.42],
    [51.38, 1.44], [51.39, 1.36], [51.37, 1.13], [51.36, 1.0], [51.42, 0.9],
    [51.44, 0.76], [51.47, 0.7], [51.48, 0.47], [51.45, 0.37], [51.47, 0.22],
    [51.5, 0.08], [51.48, 0.24], [51.46, 0.36], [51.51, 0.58], [51.53, 0.71],
    [51.52, 0.8], [51.6, 0.95], [51.74, 0.92], [51.78, 1.15], [51.86, 1.29],
    [51.95, 1.3], [51.96, 1.36], [52.08, 1.58], [52.33, 1.68], [52.48, 1.76],
    [52.61, 1.74], [52.82, 1.54], [52.93, 1.3], [52.97, 0.85], [52.95, 0.49],
    [52.78, 0.38], [52.93, 0.08], [53.14, 0.34], [53.34, 0.26], [53.58, 0.11],
  ] },
  { name: 'West Country north coast, Severn and south Wales', points: [
    [50.07, -5.71], [50.22, -5.48], [50.42, -5.08], [50.55, -4.94], [50.67, -4.76],
    [50.83, -4.55], [51.02, -4.52], [51.05, -4.2], [51.21, -4.12], [51.23, -3.83],
    [51.21, -3.47], [51.21, -3.02], [51.35, -2.98], [51.44, -2.86], [51.5, -2.71],
    [51.61, -2.64], [51.72, -2.48], [51.62, -2.67], [51.54, -2.98], [51.46, -3.17],
    [51.39, -3.27], [51.4, -3.56], [51.47, -3.7], [51.61, -3.94], [51.57, -3.98],
    [51.56, -4.32], [51.67, -4.25], [51.67, -4.7], [51.6, -4.92], [51.68, -5.17],
    [51.88, -5.31], [52.01, -4.98], [52.11, -4.69], [52.41, -4.09], [52.72, -4.06],
  ] },
  { name: 'Isle of Wight', points: [
    [50.66, -1.59], [50.71, -1.5], [50.77, -1.3], [50.73, -1.16], [50.69, -1.07],
    [50.63, -1.17], [50.59, -1.21], [50.575, -1.3], [50.63, -1.42], [50.67, -1.52],
    [50.66, -1.59],
  ] },
  { name: 'France and Belgium, Channel coast', points: [
    [48.38, -4.75], [48.65, -4.4], [48.73, -3.98], [48.83, -3.45], [48.86, -3.02],
    [48.53, -2.72], [48.68, -2.32], [48.65, -2.02], [48.64, -1.51], [48.84, -1.6],
    [49.37, -1.8], [49.72, -1.94], [49.65, -1.62], [49.7, -1.26], [49.58, -1.27],
    [49.35, -1.15], [49.34, -0.62], [49.28, -0.25], [49.36, 0.07], [49.49, 0.1],
    [49.68, 0.17], [49.76, 0.37], [49.93, 1.08], [50.06, 1.37], [50.22, 1.55],
    [50.41, 1.56], [50.73, 1.59], [50.87, 1.58], [50.96, 1.85], [51.05, 2.37],
    [51.23, 2.91], [51.34, 3.2],
  ] },
  { name: 'Jersey', points: [
    [49.26, -2.25], [49.25, -2.02], [49.17, -2.02], [49.18, -2.24], [49.26, -2.25],
  ] },
  { name: 'Guernsey', points: [
    [49.5, -2.53], [49.47, -2.5], [49.42, -2.53], [49.43, -2.67], [49.5, -2.53],
  ] },
].map((c) => ({ name: c.name, points: c.points.map(([lat, lon]) => ({ lat, lon })) }));

// -------------------------------------------------------------------- traffic

// Each row: position as bearing/distance from Home (turned into lat/lon below),
// then the usual ADS-B fields. `kind`: jet | light | heli | mil. `via` is an
// optional hand-drawn earlier path [bearing, nm, altitude ft] oldest first;
// without it history() extrapolates backwards along the track with `turn`
// degrees per minute of curvature.
const RAW = [
  { hex: '406B2E', callsign: 'NJE462K', reg: 'CS-DXQ', type: 'C56X', typeName: 'Cessna Citation XLS', operator: 'NetJets Europe', kind: 'jet',
    brg: 118, nm: 6.8, track: 152, alt: 4300, gs: 228, vs: 1900, squawk: '4471', from: 'FAB', to: 'NCE', turn: -5 },
  { hex: '4071D4', callsign: 'HLE54', reg: 'G-HMDX', type: 'EC35', typeName: 'Airbus Helicopters H135', operator: 'Air ambulance', kind: 'heli',
    brg: 214, nm: 9.3, track: 42, alt: 1200, gs: 118, vs: 0, squawk: '0020', turn: 3 },
  { hex: '4052C7', callsign: 'GBWXA', reg: 'G-BWXA', type: 'C172', typeName: 'Cessna 172 Skyhawk', operator: 'Private owner', kind: 'light',
    brg: 262, nm: 12.4, track: 96, alt: 2300, gs: 98, vs: -100, squawk: '7000', turn: 9 },
  { hex: '4069E2', callsign: 'BAW117', reg: 'G-VIIX', type: 'B772', typeName: 'Boeing 777-200ER', operator: 'British Airways', kind: 'jet',
    brg: 350, nm: 17.2, track: 275, alt: 11200, gs: 312, vs: 2100, squawk: '2241', from: 'LHR', to: 'JFK',
    via: [[43, 21, 0], [38, 19.6, 1800], [29, 18, 4200], [17, 16.9, 6000], [4, 16.6, 8400]] },
  { hex: '43C6F1', callsign: 'RRR4521', reg: 'ZM431', type: 'A400', typeName: 'Airbus A400M Atlas', operator: 'Royal Air Force', opShort: 'RAF', model: 'A400M', kind: 'mil', military: true,
    brg: 318, nm: 18.1, track: 139, alt: 9000, gs: 244, vs: 0, squawk: '3317',
    via: [[318.6, 44, 0], [318.5, 39, 3200], [318.4, 33, 6800], [318.2, 27, 9000], [318.1, 22, 9000]] },
  { hex: '406F3A', callsign: 'BAW2743', reg: 'G-GATR', type: 'A320', typeName: 'Airbus A320-200', operator: 'British Airways', kind: 'jet',
    brg: 162, nm: 18.6, track: 216, alt: 16400, gs: 356, vs: 1800, squawk: '6314', from: 'LGW', to: 'JER', turn: -4 },
  { hex: '407A19', callsign: 'EZY8431', reg: 'G-EZRK', type: 'A320', typeName: 'Airbus A320-200', operator: 'easyJet', kind: 'jet',
    brg: 74, nm: 19.4, track: 318, alt: 8400, gs: 286, vs: 2400, squawk: '5263', from: 'LGW', to: 'EDI', turn: -7 },
  { hex: '4064B8', callsign: 'LOG58K', reg: 'G-SAJR', type: 'E145', typeName: 'Embraer ERJ-145', operator: 'Loganair', kind: 'jet',
    brg: 226, nm: 20.3, track: 344, alt: 6800, gs: 262, vs: 2200, squawk: '4625', from: 'SOU', to: 'GLA', turn: 5 },
  { hex: '4075AA', callsign: 'EXS71B', reg: 'G-JZHV', type: 'B738', typeName: 'Boeing 737-800', operator: 'Jet2', kind: 'jet',
    brg: 243, nm: 22.5, track: 171, alt: 37000, gs: 452, vs: 0, squawk: '2063', from: 'MAN', to: 'PMI', turn: 0 },
  { hex: '407C03', callsign: 'EZY804', reg: 'G-EZBD', type: 'A319', typeName: 'Airbus A319-100', operator: 'easyJet', kind: 'jet', ground: true,
    brg: 97.5, nm: 23.2, track: 258, alt: 0, gs: 14, vs: 0, squawk: '3462', from: 'LGW', to: 'AMS', turn: 0 },
  { hex: '4CA8E5', callsign: 'EIN15C', reg: 'EI-DVQ', type: 'A320', typeName: 'Airbus A320-200', operator: 'Aer Lingus', kind: 'jet',
    brg: 286, nm: 27.3, track: 104, alt: 14600, gs: 318, vs: -1400, squawk: '7421', from: 'DUB', to: 'LHR', turn: 1 },
  { hex: '484F6B', callsign: 'KLM1007', reg: 'PH-EZT', type: 'E190', typeName: 'Embraer 190', operator: 'KLM Cityhopper', kind: 'jet',
    brg: 33, nm: 29.1, track: 251, alt: 7000, gs: 224, vs: -900, squawk: '5571', from: 'AMS', to: 'LHR', turn: -6 },
  { hex: '4CA1FA', callsign: 'RYR4TK', reg: 'EI-DWM', type: 'B738', typeName: 'Boeing 737-800', operator: 'Ryanair', kind: 'jet',
    brg: 148, nm: 31.2, track: 196, alt: 36000, gs: 446, vs: 0, squawk: '2175', from: 'STN', to: 'AGP', turn: 0 },
  { hex: '3C65D9', callsign: 'DLH903', reg: 'D-AINR', type: 'A20N', typeName: 'Airbus A320neo', operator: 'Lufthansa', kind: 'jet',
    brg: 61, nm: 33.4, track: 268, alt: 5200, gs: 208, vs: -800, squawk: '6402', from: 'FRA', to: 'LHR', turn: 4 },
  { hex: '4076C1', callsign: 'TOM4LG', reg: 'G-TUMK', type: 'B38M', typeName: 'Boeing 737 MAX 8', operator: 'TUI Airways', kind: 'jet',
    brg: 199, nm: 36.4, track: 224, alt: 28700, gs: 428, vs: 1300, squawk: '3051', from: 'LGW', to: 'TFS', turn: -1 },
  { hex: '407E5D', callsign: 'WUK4PL', reg: 'G-WUKM', type: 'A21N', typeName: 'Airbus A321neo', operator: 'Wizz Air UK', kind: 'jet',
    brg: 14, nm: 37.2, track: 94, alt: 9900, gs: 298, vs: 2000, squawk: '4760', from: 'LTN', to: 'BUD', turn: 6 },
  { hex: '4073F0', callsign: 'VIR41', reg: 'G-VPRD', type: 'A35K', typeName: 'Airbus A350-1000', operator: 'Virgin Atlantic', kind: 'jet',
    brg: 301, nm: 38.6, track: 286, alt: 24500, gs: 402, vs: 1600, squawk: '2216', from: 'LHR', to: 'SFO', turn: 1 },
  { hex: '896C4A', callsign: 'UAE7', reg: 'A6-EVQ', type: 'A388', typeName: 'Airbus A380-800', operator: 'Emirates', kind: 'jet',
    brg: 109, nm: 41.3, track: 302, alt: 13800, gs: 296, vs: -1100, squawk: '7614', from: 'DXB', to: 'LHR', turn: 3 },
  { hex: '4953B2', callsign: 'TAP1356', reg: 'CS-TJQ', type: 'A21N', typeName: 'Airbus A321neo', operator: 'TAP Air Portugal', kind: 'jet',
    brg: 189, nm: 44.0, track: 21, alt: 25000, gs: 384, vs: -1200, squawk: '6627', from: 'LIS', to: 'LHR', turn: 0 },
  { hex: 'AC4E71', callsign: 'AAL50', reg: 'N738AW', type: 'B77W', typeName: 'Boeing 777-300ER', operator: 'American Airlines', kind: 'jet',
    brg: 266, nm: 46.2, track: 86, alt: 21000, gs: 372, vs: -1500, squawk: '1437', from: 'DFW', to: 'LHR', turn: 0 },
  { hex: '405F8C', callsign: 'GOSRA', reg: 'G-OSRA', type: 'P28A', typeName: 'Piper PA-28 Warrior', operator: 'Flying club', kind: 'light',
    brg: 132, nm: 47.5, track: 248, alt: 1900, gs: 104, vs: 0, squawk: '7000', turn: -8 },
];

function build(r) {
  const pos = destination(HOME, r.brg, r.nm);
  const ac = {
    hex: r.hex, callsign: r.callsign, reg: r.reg,
    type: r.type, typeName: r.typeName, operator: r.operator, kind: r.kind,
    operatorShort: r.opShort || null, // for the list, where the full name does not fit
    model: r.model || r.type,         // the short model name used in banners
    military: !!r.military, ground: !!r.ground,
    lat: +pos.lat.toFixed(4), lon: +pos.lon.toFixed(4),
    track: r.track, alt: r.alt, gs: r.gs, vs: r.vs, squawk: r.squawk,
    route: r.from && r.to ? { from: AIRPORTS[r.from], to: AIRPORTS[r.to] } : null,
    turn: r.turn || 0, via: r.via || null,
  };
  ac.dist = haversineNm(HOME, ac); // nm from Home
  ac.brg = bearingDeg(HOME, ac);   // degrees true from Home
  ac.emergency = ['7500', '7600', '7700'].includes(ac.squawk);
  return ac;
}

/** All sample aircraft, nearest first. */
const traffic = RAW.map(build).sort((a, b) => a.dist - b.dist);

/** Look one aircraft up by its ICAO 24-bit address. */
function byHex(hex) {
  return traffic.find((a) => a.hex === hex) || null;
}

// The aircraft the other screens agree on.
const SELECTED_HEX = '4069E2'; // BAW117: Detail and Tracking
const TRACKED_HEX = '4069E2';
const ALERT_HEX = '43C6F1';    // RRR4521: the military alert
// The 'Within' setting on the Alerts tab; the Alert screen draws its ring from it.
const ALERT_NM = 25;
// The clock shown at the top right of the radar screen.
const CLOCK = '14:32';

/**
 * A fictional position history for an aircraft, oldest first, ending at its
 * current position: [{lat, lon, alt, ago}] where `ago` is seconds before now.
 * `minutes` bounds the look-back (default 12); samples are 20 s apart.
 */
function history(acOrHex, minutes) {
  const ac = typeof acOrHex === 'string' ? byHex(acOrHex) : acOrHex;
  if (!ac) return [];
  const span = (minutes || 12) * 60;
  const step = 20;
  const now = { lat: ac.lat, lon: ac.lon, alt: ac.alt, ago: 0 };
  let pts = [];
  if (ac.via) {
    // Densify the hand-drawn path, then stamp times from distance and speed.
    const way = ac.via.map(([b, d, alt]) => Object.assign(destination(HOME, b, d), { alt }));
    way.push({ lat: ac.lat, lon: ac.lon, alt: ac.alt });
    const dense = [];
    for (let i = 0; i < way.length - 1; i++) {
      const a = way[i], b = way[i + 1];
      const n = Math.max(2, Math.round(haversineNm(a, b) / 0.9));
      for (let k = 0; k < n; k++) {
        const f = k / n;
        dense.push({ lat: a.lat + (b.lat - a.lat) * f, lon: a.lon + (b.lon - a.lon) * f, alt: a.alt + (b.alt - a.alt) * f });
      }
    }
    dense.push(way[way.length - 1]);
    let ago = 0;
    const out = [Object.assign({}, dense[dense.length - 1], { ago: 0 })];
    for (let i = dense.length - 2; i >= 0; i--) {
      ago += (haversineNm(dense[i], dense[i + 1]) / Math.max(120, ac.gs * 0.85)) * 3600;
      out.push(Object.assign({}, dense[i], { ago }));
    }
    pts = out.reverse().filter((p) => p.ago <= span);
  } else {
    let p = { lat: ac.lat, lon: ac.lon }, trk = ac.track, alt = ac.alt;
    pts = [now];
    for (let t = step; t <= span; t += step) {
      trk -= ac.turn * (step / 60);
      p = destination(p, (trk + 180) % 360, (ac.gs * step) / 3600);
      alt = ac.ground ? 0 : Math.max(0, Math.min(41000, alt - (ac.vs * step) / 60));
      pts.push({ lat: p.lat, lon: p.lon, alt, ago: t });
      if (!ac.ground && alt === 0) break;
    }
    pts.reverse();
  }
  return pts.map((p) => ({ lat: +p.lat.toFixed(4), lon: +p.lon.toFixed(4), alt: Math.round(p.alt / 25) * 25, ago: Math.round(p.ago) }));
}

module.exports = {
  HOME, AIRPORTS, COASTLINE, traffic, byHex, history,
  SELECTED_HEX, TRACKED_HEX, ALERT_HEX, ALERT_NM, CLOCK,
  haversineNm, bearingDeg, destination, project, compass,
};
