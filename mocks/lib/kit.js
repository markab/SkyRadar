'use strict';
// SkyRadar mock kit: design tokens and pure functions that return HTML strings.
//
// Rules every function here keeps (build.js checks them on each screen):
//   static markup only, inline style="" attributes only, inline SVG for every
//   graphic, every element explicitly closed (no "/>"), double-quoted
//   attributes, no scripts, no event handlers, no classes, no external images.
//
// The visual language is SigenStorPanel's settings sheet and data screens,
// pixel for pixel where a size is known. Screens that share a layout are built
// once in lib/views.js.

const D = require('./data');

// ------------------------------------------------------------------- tokens

const T = {
  bg: '#000000',
  sheet: '#0E0E10',
  card: '#1C1C1E',
  control: '#3A3A3C',
  hairline: '#2C2C2E',
  text: '#F2F2F7',
  muted: '#8E8E93',
  accent: '#0A84FF',
  good: '#30D158',
  warning: '#FF9F0A',
  alarm: '#FF453A',
  bannerInfo: '#26262A',
  bannerAmber: '#2A1F0A',
  bannerRed: '#2E0E0E',
  round: '#26262A',      // round on-screen buttons, idle
  coast: '#48484A',      // coastline on the scope
  // Aircraft by altitude
  altGround: '#8E8E93',
  altLow: '#FF9F0A',     // below 5,000 ft
  altMid: '#FFD60A',     // below 15,000 ft
  altHigh: '#30D158',    // below 30,000 ft
  altCruise: '#64D2FF',  // 30,000 ft and above
  military: '#BF5AF2',
  emergency: '#FF453A',
  selected: '#0A84FF',
};

const FONT = "'Montserrat',sans-serif";
// The only sizes the firmware carries, with the line height used for each.
const LH = { 14: 18, 18: 22, 20: 24, 24: 29, 28: 34, 32: 39, 48: 56, 52: 60 };
const W = 1024, H = 600;

// Settings tabs, in order, with the screen file each one links to.
const TABS = [
  { name: 'Display', file: 'SettingsDisplay' },
  { name: 'Sound', file: 'SettingsSound' },
  { name: 'Radar', file: 'SettingsRadar' },
  { name: 'Alerts', file: 'SettingsAlerts' },
  { name: 'WiFi', file: 'SettingsWifi' },
  { name: 'Data', file: 'SettingsData' },
  { name: 'Device', file: 'SettingsDevice' },
];

// ------------------------------------------------------------------ helpers

/** Escape text for an HTML text node or a double-quoted attribute. */
function esc(s) {
  return String(s == null ? '' : s)
    .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

/** "Detail" -> "Detail.dc.html" (build.js rewrites it for the plain pages). */
function link(file) {
  return /\.html$/.test(file) ? file : file + '.dc.html';
}

function n1(v) { return (Math.round(v * 10) / 10).toString(); }
function fs(size) { return 'font-size:' + size + 'px;line-height:' + (LH[size] || Math.round(size * 1.2)) + 'px;'; }

/** A span of text at one of the font sizes. opts: {style} */
function txt(s, size, colour, opts) {
  const o = opts || {};
  return '<span style="' + fs(size || 20) + 'color:' + (colour || T.text) + ';' + (o.style || '') + '">' + esc(s) + '</span>';
}

/** Either an <a href> (when href is given) or a <button>, styled the same. */
function tap(href, style, inner, label) {
  const aria = label ? ' aria-label="' + esc(label) + '"' : '';
  if (href) {
    return '<a href="' + esc(link(href)) + '"' + aria + ' style="text-decoration:none;color:inherit;box-sizing:border-box;' + style + '">' + inner + '</a>';
  }
  return '<button type="button"' + aria + ' style="border:0;margin:0;color:inherit;background:transparent;font-family:inherit;font-weight:inherit;box-sizing:border-box;cursor:pointer;' + style + '">' + inner + '</button>';
}

/** The screen root: exactly 1024x600, black, Montserrat Medium. */
function root(inner) {
  return '<div style="width:1024px;height:600px;position:relative;overflow:hidden;background:#000;color:#F2F2F7;font-family:' + FONT + ';font-weight:500">' + inner + '</div>';
}

/** An absolutely positioned box. */
function abs(x, y, w, h, inner, style) {
  return '<div style="position:absolute;left:' + x + 'px;top:' + y + 'px;' + (w != null ? 'width:' + w + 'px;' : '') +
    (h != null ? 'height:' + h + 'px;' : '') + (style || '') + '">' + (inner || '') + '</div>';
}

// Montserrat Medium advance widths (per mille of the font size) for U+0020 to
// U+007E, then pound, degree, middle dot and en dash: the firmware's glyph set.
const ADV = [269, 268, 391, 703, 621, 843, 686, 210, 337, 338, 400, 582, 227, 383, 227, 352, 667, 370, 574, 572, 669, 574, 617, 598, 644, 617, 227, 227, 582, 582, 582, 573, 1034, 732, 757, 713, 826, 670, 635, 772, 812, 310, 513, 719, 594, 955, 812, 840, 722, 840, 727, 621, 587, 791, 712, 1126, 673, 647, 657, 333, 352, 333, 583, 500, 600, 598, 682, 571, 682, 612, 353, 690, 681, 279, 284, 615, 279, 1057, 681, 635, 682, 682, 410, 501, 414, 677, 559, 899, 552, 559, 521, 351, 299, 351, 582];
const ADV_X = { '\u00A3': 646, '\u00B0': 419, '\u00B7': 267, '\u2013': 500 };

/** Width in px of a string set in Montserrat Medium at `size` (no kerning). */
function textWidth(s, size) {
  let w = 0;
  for (const ch of String(s)) {
    const c = ch.charCodeAt(0);
    w += c >= 32 && c < 127 ? ADV[c - 32] : (ADV_X[ch] || 650);
  }
  return (w * (size || 20)) / 1000;
}

// ------------------------------------------------------------- formatting

/** 11200 -> "11,200" */
function fmtInt(v) { return Math.round(v).toString().replace(/\B(?=(\d{3})+(?!\d))/g, ','); }
/** "11,200 ft" or "Ground" */
function fmtAlt(ac) { return ac.ground ? 'Ground' : fmtInt(ac.alt) + ' ft'; }
/** Scope label form: "FL112" at 6,000 ft and above, "2,300 ft" below, "GND" */
function fmtFL(ac) {
  if (ac.ground) return 'GND';
  return ac.alt >= 6000 ? 'FL' + String(Math.round(ac.alt / 100)).padStart(3, '0') : fmtInt(ac.alt) + ' ft';
}
/** "6.8 nm" under ten, "17 nm" otherwise */
function fmtDist(nm) { return (nm < 10 ? n1(nm) : Math.round(nm)) + ' nm'; }
/** "350°" (three digits) */
function fmtBrg(deg) { return String(Math.round(deg) % 360).padStart(3, '0') + '°'; }
/** "+2,100 fpm", "-900 fpm" or "Level" */
function fmtVs(vs) { return Math.abs(vs) < 150 ? 'Level' : (vs > 0 ? '+' : '-') + fmtInt(Math.abs(vs)) + ' fpm'; }
/** "312 kt" */
function fmtSpeed(kt) { return fmtInt(kt) + ' kt'; }
/** fmtCoord(51.2, 'lat') -> "51.2000° N"; fmtCoord(-0.8, 'lon') -> "0.8000° W" */
function fmtCoord(v, axis) {
  const hemi = axis === 'lat' ? (v < 0 ? 'S' : 'N') : (v < 0 ? 'W' : 'E');
  return Math.abs(v).toFixed(4) + '° ' + hemi;
}

/** The symbol colour for an aircraft: emergency, military, then altitude. */
function altColour(ac) {
  if (ac.emergency) return T.emergency;
  if (ac.military) return T.military;
  return altBand(ac.ground ? -1 : ac.alt);
}
/** The altitude band colour for a height in feet (negative = on the ground). */
function altBand(ft) {
  if (ft < 0) return T.altGround;
  if (ft < 5000) return T.altLow;
  if (ft < 15000) return T.altMid;
  if (ft < 30000) return T.altHigh;
  return T.altCruise;
}

// ---------------------------------------------------------------- small SVG

function svg(w, h, viewBox, inner, style) {
  return '<svg aria-hidden="true" width="' + w + '" height="' + h + '" viewBox="' + viewBox + '" style="display:block;flex:none;' + (style || '') + '">' + inner + '</svg>';
}

/** A stroke arrow. dir: right | left | up | down. Used in routes and V/S. */
function arrow(dir, size, colour) {
  const s = size || 16;
  const rot = { right: 0, down: 90, left: 180, up: 270 }[dir || 'right'];
  return svg(s, s, '0 0 16 16',
    '<g transform="rotate(' + rot + ' 8 8)" fill="none" stroke="' + (colour || T.muted) + '" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' +
    '<path d="M2.5 8 H13"></path><path d="M8.5 3.5 L13 8 L8.5 12.5"></path></g>', 'display:inline-block;vertical-align:-2px;');
}

/** Climb / descend arrow for a vertical rate, or an empty string when level. */
function vsArrow(vs, size, colour) {
  if (Math.abs(vs) < 150) return '';
  return arrow(vs > 0 ? 'up' : 'down', size || 16, colour || T.text);
}

/** A chevron. dir: left | right | up | down. */
function chevron(dir, size, colour) {
  const s = size || 24;
  const rot = { right: 0, down: 90, left: 180, up: 270 }[dir || 'right'];
  return svg(s, s, '0 0 24 24', '<path transform="rotate(' + rot + ' 12 12)" d="M9 5 L16 12 L9 19" fill="none" stroke="' + (colour || T.text) + '" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"></path>');
}

// SVG path data for each aircraft symbol, nose up, centred on 0,0.
const GLYPH = {
  jet: 'M0,-11 L7.5,9 L0,4.5 L-7.5,9 Z',
  light: 'M0,-8 L5.5,6.5 L0,3.2 L-5.5,6.5 Z',
  mil: 'M0,-12 L11,7 L4.5,7 L0,11.5 L-4.5,7 L-11,7 Z',
};

/**
 * The inner SVG for one aircraft symbol, centred on 0,0 and rotated to its
 * track. opts: {selected, alert, scale}. Dart for jets, a small dart for light
 * aircraft and anything on the ground, a rotor disc for helicopters, a purple
 * delta for military, red with a white core and ring for an emergency squawk.
 */
function glyphShape(ac, opts) {
  const o = opts || {};
  const c = altColour(ac);
  let out = '';
  if (o.alert) {
    out += '<circle r="19" fill="none" stroke="' + T.alarm + '" stroke-width="2.5"></circle>' +
      '<circle r="27" fill="none" stroke="' + T.alarm + '" stroke-width="2" opacity="0.45"></circle>';
  }
  if (o.selected) out += '<circle r="17" fill="none" stroke="' + T.selected + '" stroke-width="2.5"></circle>';
  if (ac.emergency) out += '<circle r="15" fill="none" stroke="' + T.emergency + '" stroke-width="2"></circle>';
  const sc = o.scale ? ' scale(' + o.scale + ')' : '';
  if (ac.kind === 'heli' && !ac.military) {
    out += '<g transform="rotate(' + ac.track + ')' + sc + '" stroke="#000" stroke-width="1">' +
      '<path d="M-1.6,3 L1.6,3 L1,11 L-1,11 Z" fill="' + c + '"></path>' +
      '<circle r="5" fill="' + c + '"></circle></g>' +
      '<g transform="rotate(35)' + sc + '" stroke="' + c + '" stroke-width="1.8" stroke-linecap="round">' +
      '<path d="M-10,0 H10"></path><path d="M0,-10 V10"></path></g>';
  } else {
    const d = ac.military ? GLYPH.mil : (ac.kind === 'light' || ac.ground) ? GLYPH.light : GLYPH.jet;
    out += '<path transform="rotate(' + ac.track + ')' + sc + '" d="' + d + '" fill="' + c + '" stroke="#000" stroke-width="1" stroke-linejoin="round"></path>';
  }
  if (ac.emergency) out += '<circle r="2.6" fill="#FFFFFF"></circle>';
  return out;
}

/** A stand-alone aircraft symbol (for list rows, legends, banners). */
function glyph(ac, opts) {
  const o = opts || {};
  const s = o.size || 32;
  return svg(s, s, '-16 -16 32 32', glyphShape(ac, o));
}

/** Four signal bars, 30x22. level 0..4. */
function signalBars(level, opts) {
  const o = opts || {};
  const hts = [7, 12, 17, 22];
  let r = '';
  for (let i = 0; i < 4; i++) {
    r += '<rect x="' + (i * 8) + '" y="' + (22 - hts[i]) + '" width="5" height="' + hts[i] + '" rx="2" fill="' + (i < level ? (o.colour || T.text) : T.control) + '"></rect>';
  }
  return svg(30, 22, '0 0 30 22', r);
}

/** A side-view airliner silhouette, the stand-in for a photograph. */
function silhouette(w, colour) {
  const c = colour || T.control;
  return svg(w || 220, Math.round((w || 220) * 0.4), '0 0 200 80',
    '<g fill="' + c + '">' +
    '<path d="M28,35 L15,9 L29,9 L54,35 Z"></path>' +
    '<path d="M24,41 L5,37 L6,33 L36,38 Z"></path>' +
    '<path d="M10,43 C10,38 22,34.5 40,34 L150,34 C166,34 180,38 192,44 C180,49 166,51 150,51 L32,51 C18,51 10,48 10,43 Z"></path>' +
    '<path d="M92,47 L66,70 L80,70 L122,47 Z"></path>' +
    '<rect x="94" y="56" width="20" height="8" rx="4"></rect>' +
    '</g>');
}

// ------------------------------------------------------------ sheet controls

/** Section caption: 18 px capitals, letter-spacing 2, muted. */
function caption(text, opts) {
  const o = opts || {};
  return '<div style="' + fs(o.size || 18) + 'letter-spacing:' + (o.spacing != null ? o.spacing : 2) + 'px;text-transform:uppercase;color:' + (o.colour || T.muted) + ';white-space:nowrap;' + (o.style || '') + '">' + esc(text) + '</div>';
}

/** Hint paragraph: 18 px muted, wraps. opts: {colour, style} */
function hint(text, opts) {
  const o = opts || {};
  return '<div style="' + fs(18) + 'color:' + (o.colour || T.muted) + ';' + (o.style || '') + '">' + esc(text) + '</div>';
}

/** A line of text as a block. opts: {size (24), colour, style} */
function label(text, opts) {
  const o = opts || {};
  return '<div style="' + fs(o.size || 24) + 'color:' + (o.colour || T.text) + ';' + (o.style || '') + '">' + esc(text) + '</div>';
}

/** 1 px hairline. opts: {margin: '4px 0'} */
function divider(opts) {
  const o = opts || {};
  return '<div style="height:1px;flex:none;background:' + T.hairline + ';margin:' + (o.margin || '4px 0') + '"></div>';
}

/**
 * A card: radius 20, padding 24, column flex with a 12 px row gap, #1C1C1E.
 * `inner` is HTML. opts: {w, h, x, y (absolute when x/y given), grow (flex:1),
 * gap, pad, border (1 px #3A3A3C, for modals), bg, style}
 */
function card(inner, opts) {
  const o = opts || {};
  let s = 'box-sizing:border-box;display:flex;flex-direction:column;gap:' + (o.gap != null ? o.gap : 12) + 'px;' +
    'padding:' + (o.pad != null ? o.pad : 24) + 'px;border-radius:20px;background:' + (o.bg || T.card) + ';';
  if (o.x != null || o.y != null) s += 'position:absolute;left:' + (o.x || 0) + 'px;top:' + (o.y || 0) + 'px;';
  if (o.w != null) s += 'width:' + o.w + 'px;flex:none;';
  if (o.h != null) s += 'height:' + o.h + 'px;';
  if (o.grow) s += 'flex:1 1 0;min-width:0;';
  if (o.border) s += 'border:1px solid ' + (o.border === true ? T.control : o.border) + ';';
  return '<div style="' + s + (o.style || '') + '">' + inner + '</div>';
}

/** A column of cards or rows. opts: {w, grow, gap (12), style} */
function column(inner, opts) {
  const o = opts || {};
  return '<div style="display:flex;flex-direction:column;gap:' + (o.gap != null ? o.gap : 12) + 'px;' +
    (o.w != null ? 'width:' + o.w + 'px;flex:none;' : '') + (o.grow ? 'flex:1 1 0;min-width:0;' : '') + (o.style || '') + '">' + inner + '</div>';
}

/** Left and right HTML on one line, space-between. opts: {h, gap, style} */
function row(left, right, opts) {
  const o = opts || {};
  return '<div style="display:flex;align-items:center;justify-content:space-between;gap:' + (o.gap != null ? o.gap : 16) + 'px;' +
    (o.h ? 'min-height:' + o.h + 'px;' : '') + (o.style || '') + '">' + left + (right || '') + '</div>';
}

/** Pushes whatever follows it to the bottom of a card. */
function spacer() { return '<div style="flex:1 1 0"></div>'; }

/**
 * Read-only "label ... value" line (the Device page's performance rows).
 * opts: {size (20), valueColour, labelColour, style}
 */
function kv(name, value, opts) {
  const o = opts || {};
  const size = o.size || 20;
  return '<div style="display:flex;justify-content:space-between;gap:16px;' + fs(size) + (o.lh ? 'line-height:' + o.lh + 'px;' : '') + (o.style || '') + '">' +
    '<span style="color:' + (o.labelColour || T.muted) + ';white-space:nowrap">' + esc(name) + '</span>' +
    '<span style="color:' + (o.valueColour || T.text) + ';white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + esc(value) + '</span></div>';
}

/**
 * Button: radius 14, padding 12x22, 20 px text.
 * opts: {kind: grey (default) | blue | red | green | amber, href, disabled,
 * w, style}. An <a> when href is given, otherwise a <button>.
 */
function button(text, opts) {
  const o = opts || {};
  const kinds = {
    grey: [T.control, T.text], blue: [T.accent, T.text], red: [T.alarm, T.text],
    green: [T.good, '#000000'], amber: [T.warning, '#000000'],
  };
  const k = kinds[o.kind || 'grey'];
  const s = 'display:inline-flex;align-items:center;justify-content:center;flex:none;padding:12px 22px;border-radius:14px;white-space:nowrap;' +
    fs(20) + 'background:' + k[0] + ';color:' + k[1] + ';' + (o.disabled ? 'opacity:0.4;' : '') +
    (o.w ? 'width:' + o.w + 'px;' : '') + (o.style || '');
  return tap(o.disabled ? null : o.href, s, esc(text));
}

/**
 * Tap-twice destructive button in one of its three states.
 * opts: {state: idle | armed | busy, armed: 'Forget?', busy: 'Restarting...',
 * href, style}. idle is grey, armed red with the question, busy green.
 */
function confirmButton(text, opts) {
  const o = opts || {};
  if (o.state === 'armed') return button(o.armed || text + '?', { kind: 'red', href: o.href, style: o.style });
  if (o.state === 'busy') return button(o.busy || text, { kind: 'green', style: o.style });
  return button(text, { kind: 'grey', href: o.href, style: o.style });
}

/**
 * Slider with its label and value on the line above (24 px), a 10 px bar and
 * a white knob. opts: {label, value (text), frac 0..1, disabled, style}
 */
function slider(opts) {
  const o = opts || {};
  const f = Math.max(0, Math.min(1, o.frac == null ? 0.5 : o.frac));
    return '<div style="' + (o.disabled ? 'opacity:0.4;' : '') + (o.style || '') + '">' +
    (o.label != null ? '<div style="display:flex;justify-content:space-between;gap:16px;' + fs(24) + 'white-space:nowrap">' +
      '<span>' + esc(o.label) + '</span><span>' + esc(o.value == null ? '' : o.value) + '</span></div>' : '') +
    '<div role="slider" aria-label="' + esc(o.label || 'Slider') + '" aria-valuetext="' + esc(o.value == null ? '' : o.value) + '" style="position:relative;height:10px;margin-top:9px;border-radius:5px;background:' + T.control + '">' +
    '<div style="position:absolute;left:0;top:0;height:10px;width:calc((100% - 30px) * ' + f.toFixed(3) + ' + 15px);border-radius:5px;background:' + T.accent + '"></div>' +
    '<div style="position:absolute;top:-10px;left:calc((100% - 30px) * ' + f.toFixed(3) + ');width:30px;height:30px;border-radius:15px;background:' + T.text + '"></div>' +
    '</div></div>';
}

/** Switch, 64x34. opts: {disabled, href, label (for accessibility)} */
function switchCtl(on, opts) {
  const o = opts || {};
  return tap(o.href, 'display:block;flex:none;position:relative;width:64px;height:34px;padding:0;border-radius:17px;background:' + (on ? T.accent : T.control) + ';' + (o.disabled ? 'opacity:0.4;' : ''),
    '<span style="position:absolute;top:3px;left:' + (on ? 33 : 3) + 'px;width:28px;height:28px;border-radius:14px;background:' + T.text + '"></span>',
    (o.label || 'Switch') + (on ? ', on' : ', off'));
}

/** A 24 px label with a switch at the right. opts: {disabled, size, href, style} */
function switchRow(text, on, opts) {
  const o = opts || {};
  return row('<span style="' + fs(o.size || 24) + 'white-space:nowrap;' + (o.disabled ? 'opacity:0.4;' : '') + '">' + esc(text) + '</span>',
    switchCtl(on, { disabled: o.disabled, href: o.href, label: text }), { h: 34, style: o.style });
}

/**
 * Segmented control, 58 px high: container radius 14 pad 4, items radius 10,
 * the chosen one blue. items: ['adsb.fi', ...]. opts: {hrefs: [..], w, size (20)}
 */
function segmented(items, selected, opts) {
  const o = opts || {};
  const cells = items.map((it, i) => {
    const on = i === selected;
    const s = 'flex:1 1 0;min-width:0;display:flex;align-items:center;justify-content:center;height:50px;padding:0 6px;border-radius:10px;white-space:nowrap;overflow:hidden;' +
      fs(o.size || 20) + 'background:' + (on ? T.accent : 'transparent') + ';color:' + (on ? T.text : T.muted) + ';';
    return tap(o.hrefs && o.hrefs[i], s, esc(it));
  }).join('');
  return '<div style="display:flex;box-sizing:border-box;height:58px;padding:4px;border-radius:14px;background:' + T.control + ';' + (o.w ? 'width:' + o.w + 'px;' : '') + (o.style || '') + '">' + cells + '</div>';
}

/** Stepper: "-" value "+", grey 44x46 buttons, 8 px gaps. opts: {w (80), size (24)} */
function stepper(value, opts) {
  const o = opts || {};
  const b = 'display:flex;align-items:center;justify-content:center;width:44px;height:46px;padding:0;border-radius:14px;background:' + T.control + ';';
  const bar = (plus) => svg(14, 14, '0 0 14 14', '<path d="M2 7 H12' + (plus ? ' M7 2 V12' : '') + '" stroke="' + T.text + '" stroke-width="2" stroke-linecap="round" fill="none"></path>');
  return '<div style="display:flex;align-items:center;gap:' + (o.gap != null ? o.gap : 8) + 'px;flex:none">' + tap(null, b, bar(false), 'Less') +
    '<span style="width:' + (o.w || 80) + 'px;text-align:center;white-space:nowrap;' + fs(o.size || 24) + '">' + esc(value) + '</span>' +
    tap(null, b, bar(true), 'More') + '</div>';
}

/** A muted capital label (FROM, UNTIL) with a stepper at the right. */
function stepperRow(name, value, opts) {
  return row(caption(name), stepper(value, opts), { h: 46 });
}

/** A value with a 2 px blue underline. opts: {placeholder, size (32), w, caret, style} */
function textField(value, opts) {
  const o = opts || {};
  const empty = value == null || value === '';
  return '<div style="box-sizing:border-box;border-bottom:2px solid ' + T.accent + ';padding-bottom:6px;white-space:nowrap;overflow:hidden;' + fs(o.size || 32) +
    (o.w ? 'width:' + o.w + 'px;' : 'flex:1 1 0;min-width:0;') + 'color:' + (empty ? T.muted : T.text) + ';' + (o.style || '') + '">' +
    esc(empty ? (o.placeholder || '') : value) +
    (o.caret && !empty ? '<span style="display:inline-block;width:2px;height:' + Math.round((o.size || 32) * 0.9) + 'px;margin-left:3px;vertical-align:-3px;background:' + T.accent + '"></span>' : '') + '</div>';
}

/** Fully rounded pill: colour at 20 % behind text in that colour. */
function pill(text, colour) {
  const c = colour || T.good;
  return '<span style="display:inline-flex;align-items:center;position:relative;padding:6px 18px;border-radius:18px;overflow:hidden;white-space:nowrap;' + fs(20) + 'color:' + c + '">' +
    '<span style="position:absolute;left:0;top:0;right:0;bottom:0;background:' + c + ';opacity:0.2"></span><span style="position:relative">' + esc(text) + '</span></span>';
}

/** Small solid tag chip ("MIL", "EMERGENCY"): black 14 px text on the colour. */
function tag(text, colour) {
  return '<span style="display:inline-block;flex:none;padding:0 6px;border-radius:5px;' + fs(14) + 'letter-spacing:0.5px;background:' + (colour || T.military) + ';color:#000000">' + esc(text) + '</span>';
}

/** A coloured dot with text: feed and lookup status. tone: good | warning | alarm | muted */
function status(text, tone, opts) {
  const o = opts || {};
  const c = { good: T.good, warning: T.warning, alarm: T.alarm, muted: T.muted }[tone || 'good'];
  return '<span style="display:inline-flex;align-items:center;gap:8px;white-space:nowrap;' + fs(o.size || 18) + 'color:' + (o.colour || T.text) + '">' +
    '<span style="width:8px;height:8px;border-radius:4px;flex:none;background:' + c + '"></span>' + esc(text) + '</span>';
}

// ------------------------------------------------------------ screen chrome

/**
 * The settings handle: a 120x5 pill at 40 % white in an invisible 200x56 hit
 * area. 22 px above the bottom edge as on SigenStorPanel by default; the radar
 * screens pass y: RADAR_HANDLE_Y so it clears the edge bar.
 * opts: {href ('SettingsDisplay'), cx, y (top of the pill, 573)}
 */
function handle(opts) {
  const o = opts || {};
  const cx = o.cx || 512;
  const y = o.y || 573;
  const top = Math.min(544, y - 26);
  return tap(o.href === undefined ? 'SettingsDisplay' : o.href,
    'position:absolute;left:' + (cx - 100) + 'px;top:' + top + 'px;width:200px;height:56px;padding:0;background:transparent;display:block;',
    '<span style="position:absolute;left:40px;top:' + (y - top) + 'px;width:120px;height:5px;border-radius:3px;background:' + T.text + ';opacity:0.4"></span>',
    'Settings');
}

/**
 * Round 56 px on-screen button. opts: {x, y (top-left, absolute), icon: minus |
 * plus | back | close | forward, href, label, size, bg}
 */
function roundButton(opts) {
  const o = opts || {};
  const s = o.size || 56;
  const icons = {
    minus: '<path d="M1 12 H23" stroke-width="4"></path>',
    plus: '<path d="M1 12 H23 M12 1 V23" stroke-width="4"></path>',
    back: '<path d="M15 4 L7 12 L15 20" stroke-width="3"></path>',
    forward: '<path d="M9 4 L17 12 L9 20" stroke-width="3"></path>',
    close: '<path d="M4 4 L20 20 M20 4 L4 20" stroke-width="3"></path>',
  };
  const pos = o.x != null ? 'position:absolute;left:' + o.x + 'px;top:' + o.y + 'px;' : 'flex:none;';
  return tap(o.href, pos + 'display:flex;align-items:center;justify-content:center;width:' + s + 'px;height:' + s + 'px;padding:0;border-radius:' + (s / 2) + 'px;background:' + (o.bg || T.round) + ';',
    svg(24, 24, '0 0 24 24', '<g fill="none" stroke="' + T.text + '" stroke-linecap="round" stroke-linejoin="round">' + icons[o.icon || 'minus'] + '</g>'),
    o.label || o.icon || 'Button');
}

/**
 * Banner capsule: top centre, y 28, height 46, radius 23, 20 px text,
 * ellipsised at 880 px. tone: info | attention | problem.
 * opts: {tone, href, icon (HTML placed before the text), cx (512), y (28), maxW}
 */
function banner(text, opts) {
  const o = opts || {};
  const tones = { info: [T.bannerInfo, T.text], attention: [T.bannerAmber, T.warning], problem: [T.bannerRed, T.alarm] };
  const t = tones[o.tone || 'info'];
  const s = 'position:absolute;left:' + (o.cx || 512) + 'px;top:' + (o.y != null ? o.y : 28) + 'px;transform:translateX(-50%);' +
    'display:flex;align-items:center;gap:10px;height:46px;padding:0 24px;border-radius:23px;max-width:' + (o.maxW || 880) + 'px;' +
    'background:' + t[0] + ';color:' + t[1] + ';' + fs(20);
  const inner = (o.icon || '') + '<span style="white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + esc(text) + '</span>';
  return o.href ? tap(o.href, s, inner) : '<div style="box-sizing:border-box;' + s + '">' + inner + '</div>';
}

/** Toast: small spaced capitals at top centre (y 105). */
function toast(text) {
  return '<div style="position:absolute;left:0;top:105px;width:1024px;text-align:center;' + fs(18) + 'letter-spacing:3px;text-transform:uppercase;color:' + T.muted + '">' + esc(text) + '</div>';
}

/**
 * Edge bar: a rounded-rectangle stroke round the bezel (inset 12, radius 36,
 * 8 px). opts: {colour (alarm red), frac 0..1 (1), track (colour or false),
 * opacity}. For the military alert use the defaults: a full red bar.
 */
function edgeBar(opts) {
  const o = opts || {};
  const colour = o.colour || T.alarm;
  const frac = o.frac == null ? 1 : o.frac;
  const per = 2 * (992 - 72) + 2 * (568 - 72) + 2 * Math.PI * 36;
  const rect = (stroke, extra) => '<rect x="16" y="16" width="992" height="568" rx="36" fill="none" stroke="' + stroke + '" stroke-width="8"' + (extra || '') + '></rect>';
  let inner = '';
  if (o.track !== false && frac < 1) inner += rect(o.track || T.hairline);
  inner += rect(colour, (frac < 1 ? ' stroke-linecap="round" stroke-dasharray="' + (per * frac).toFixed(0) + ' ' + per.toFixed(0) + '"' : '') +
    (o.opacity != null ? ' opacity="' + o.opacity + '"' : ''));
  return svg(W, H, '0 0 1024 600', inner, 'position:absolute;left:0;top:0;pointer-events:none;');
}

// ------------------------------------------------------------ settings sheet

/**
 * The sheet header on its own: grab handle, centred tab row, blue Done.
 * active: a tab name from TABS. opts: {updateDot (green dot on Device),
 * doneHref ('Main')}
 */
function sheetHeader(active, opts) {
  const o = opts || {};
  const tabs = TABS.map((t) => {
    const on = t.name === active;
    const dot = t.name === 'Device' && o.updateDot
      ? '<span style="position:absolute;right:4px;top:4px;width:10px;height:10px;border-radius:5px;background:' + T.good + '"></span>' : '';
    return '<a href="' + link(t.file) + '"' + (on ? ' aria-current="page"' : '') + ' style="text-decoration:none;display:flex;align-items:center;height:56px">' +
      '<span style="position:relative;padding:10px 16px;border-radius:14px;' + fs(24) + 'line-height:26px;background:' + (on ? T.card : 'transparent') + ';color:' + (on ? T.text : T.muted) + '">' + t.name + dot + '</span></a>';
  }).join('');
  return '<div style="position:absolute;left:480px;top:10px;width:64px;height:6px;border-radius:3px;background:' + T.control + '"></div>' +
    '<div style="position:absolute;left:0;top:21px;width:1024px;display:flex;justify-content:center;gap:4px">' + tabs + '</div>' +
    '<a href="' + link(o.doneHref || 'Main') + '" style="text-decoration:none;position:absolute;right:31px;top:21px;height:56px;padding:0 16px;display:flex;align-items:center;' + fs(24) + 'line-height:26px;color:' + T.accent + '">Done</a>';
}

/**
 * Amber "Restart to apply" bar at the bottom of the sheet (944x52, 14 px
 * above the edge). opts: {href, button ('Restart')}
 */
function restartBar(text, opts) {
  const o = opts || {};
  return '<div style="position:absolute;left:40px;top:534px;width:944px;height:52px;box-sizing:border-box;border-radius:14px;padding:0 6px 0 22px;display:flex;align-items:center;justify-content:space-between;gap:16px;background:' + T.bannerAmber + '">' +
    '<span style="' + fs(20) + 'color:' + T.warning + ';white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + esc(text) + '</span>' +
    button(o.button || 'Restart', { kind: 'amber', href: o.href, style: 'padding:8px 22px;' }) + '</div>';
}

/**
 * A whole settings screen: returns the ROOT fragment. The body sits in a
 * 944x420 flex row (x 40, y 92, gap 24) that cards fill, exactly as on
 * SigenStorPanel. opts: {active (tab name), body (HTML: cards/columns),
 * restart (text for the amber bar, optional), restartHref, updateDot,
 * overlay (HTML drawn above everything: modal(), picker, entry panel),
 * doneHref, bodyH (420)}
 */
function sheet(opts) {
  const o = opts || {};
  return root('<div style="position:absolute;left:0;top:0;width:1024px;height:600px;background:' + T.sheet + '">' +
    sheetHeader(o.active || 'Display', { updateDot: o.updateDot, doneHref: o.doneHref }) +
    '<div style="position:absolute;left:40px;top:92px;width:944px;height:' + (o.bodyH || 420) + 'px;display:flex;gap:24px;align-items:stretch">' + (o.body || '') + '</div>' +
    (o.restart ? restartBar(o.restart, { href: o.restartHref }) : '') +
    '</div>' + (o.overlay || ''));
}

/**
 * Modal: an 80 % black backdrop over the whole screen with a bordered card.
 * opts: {w (640), h, top (centred vertically when omitted), pad, gap, style}
 */
function modal(inner, opts) {
  const o = opts || {};
  return '<div style="position:absolute;left:0;top:0;width:1024px;height:600px;box-sizing:border-box;background:rgba(0,0,0,0.8);display:flex;justify-content:center;' +
    (o.top != null ? 'align-items:flex-start;padding-top:' + o.top + 'px;' : 'align-items:center;') + '">' +
    card(inner, { w: o.w || 640, h: o.h, pad: o.pad, gap: o.gap, border: true, style: o.style }) + '</div>';
}

/**
 * One row of the network picker: 56 px, radius 12, signal bars, SSID in
 * 24 px and a word at the right. net: {ssid, level 0..4, state: saved |
 * password | open}. opts: {href, pressed}
 */
function networkRow(net, opts) {
  const o = opts || {};
  return tap(o.href, 'display:flex;align-items:center;gap:16px;flex:none;width:100%;height:56px;padding:0 12px;border-radius:12px;text-align:left;background:' + (o.pressed ? T.control : 'transparent') + ';color:' + T.text + ';',
    signalBars(net.level) +
    '<span style="flex:1 1 0;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;' + fs(24) + '">' + esc(net.ssid) + '</span>' +
    '<span style="' + fs(18) + 'color:' + (net.state === 'saved' ? T.good : T.muted) + '">' + esc(net.state) + '</span>');
}

/**
 * The "CHOOSE A NETWORK" picker (640x540 modal). opts: {networks: [{ssid,
 * level, state, href}], status ('7 found'), title, scanHref, cancelHref}
 */
function networkPicker(opts) {
  const o = opts || {};
  const nets = o.networks || [];
  const rows = nets.map((n) => networkRow(n, { href: n.href, pressed: n.pressed })).join('');
  return modal(
    row(caption(o.title || 'Choose a network'), txt(o.status || nets.length + ' found', 18, T.muted)) +
    '<div style="flex:1 1 0;min-height:0;overflow:hidden;display:flex;flex-direction:column;gap:4px">' + rows + '</div>' +
    row(button('Scan again', { href: o.scanHref }), button('Cancel', { href: o.cancelHref })),
    { w: 640, h: 540 });
}

// SigenStorPanel's four Wi-Fi layouts (settings_sheet.cpp KEYS_LOWER, _UPPER,
// _DIGITS, _SYMBOLS). One deliberate change for a UK panel: the pound sign
// takes the dollar's place on the digits page; the dollar is on the symbols page.
const KEYS = {
  lower: [['q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p'], ['a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l'],
    ['*Shift', 'z', 'x', 'c', 'v', 'b', 'n', 'm', '*Del'], ['*123', '_space', '.']],
  upper: [['Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P'], ['A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L'],
    ['*Shift', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '*Del'], ['*123', '_space', '.']],
  digits: [['1', '2', '3', '4', '5', '6', '7', '8', '9', '0'], ['-', '/', ':', ';', '(', ')', '\u00A3', '&', '@', '"'],
    ['*#+=', '.', ',', '?', '!', "'", '_', '*Del'], ['*abc', '_space', '.']],
  symbols: [['[', ']', '{', '}', '#', '%', '^', '*', '+', '='], ['\\', '|', '~', '<', '>', '`', '$', '&', '@', '"'],
    ['*123', '.', ',', '?', '!', "'", '_', '*Del'], ['*abc', '_space', '.']],
};

/**
 * On-screen keyboard: 300 px high, 8 px gaps, keys #3A3A3C radius 10 with
 * 24 px text; Del, 123, #+= and abc are double width and a shade darker, and
 * so is Shift while it is on (exactly SigenStorPanel).
 * opts: {layout: lower | upper | digits | symbols, w (928), h (300),
 * spaceUnits (6), shift (true lights the Shift key), pressed (a key label)}
 */
function keyboard(opts) {
  const o = opts || {};
  const rows = KEYS[o.layout || 'lower'];
  const h = o.h || 300;
  const keyH = Math.floor((h - 8 * (rows.length - 1)) / rows.length);
  const out = rows.map((r) => '<div style="display:flex;gap:8px;height:' + keyH + 'px">' + r.map((k) => {
    const special = k[0] === '*' && k.length > 1;
    const dim = special && !(k === '*Shift' && !o.shift);
    const space = k === '_space';
    const text = special ? k.slice(1) : space ? 'space' : k;
    const units = special ? 2 : space ? (o.spaceUnits || 6) : 1;
    return tap(null, 'flex:' + units + ' 1 0;min-width:0;display:flex;align-items:center;justify-content:center;padding:0;border-radius:10px;' + fs(24) +
      'background:' + (o.pressed === text ? T.muted : dim ? T.hairline : T.control) + ';color:' + T.text + ';', esc(text), space ? 'Space' : null);
  }).join('') + '</div>').join('');
  return '<div style="display:flex;flex-direction:column;gap:8px;flex:none;width:' + (o.w || 928) + 'px;height:' + h + 'px">' + out + '</div>';
}

/**
 * Text-entry panel: the "Join <SSID>" card (976 px wide at y 12) with the
 * title, Cancel and a blue primary button, the underlined field, a Show/Hide
 * button, a status line and the keyboard. Returns a full-screen modal layer.
 * opts: {title, value, placeholder ('Password'), masked (shows * per char),
 * status, statusTone: muted | alarm | good, primary ('Join'), primaryHref,
 * primaryDisabled, cancelHref, toggle ('Show'; null hides it), layout,
 * spaceUnits, shift}
 */
function entryPanel(opts) {
  const o = opts || {};
  const shown = o.masked && o.value ? '*'.repeat(String(o.value).length) : o.value;
  const tone = { muted: T.muted, alarm: T.alarm, good: T.good }[o.statusTone || 'muted'];
  return modal(
    row('<span style="' + fs(32) + 'flex:1 1 0;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + esc(o.title || '') + '</span>',
      '<span style="display:flex;gap:12px;flex:none">' + button('Cancel', { href: o.cancelHref }) +
      button(o.primary || 'Join', { kind: 'blue', href: o.primaryHref, disabled: o.primaryDisabled }) + '</span>') +
    row(textField(shown, { placeholder: o.placeholder || 'Password', caret: true }),
      o.toggle === null ? '' : button(o.toggle || 'Show', { w: 96 }), { style: 'margin-top:4px;' }) +
    '<div style="' + fs(20) + 'height:24px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;color:' + tone + '">' + esc(o.status || '') + '</div>' +
    keyboard({ layout: o.layout, spaceUnits: o.spaceUnits, shift: o.shift, w: 926 }),
    { w: 976, top: 12, gap: 12 });
}

/**
 * SigenStorPanel's numeric keypad as a modal card (440 px, centred): caption
 * title, one underlined 32 px value, a red error line (or a muted hint), then
 * a 3x5 key grid 360 px high: 1-9, ". 0 Del", and "- Cancel Save" with Save in
 * blue. Keys the value cannot use are dimmed. opts: {title, value,
 * placeholder, error, hint, signed (enables "-"), decimal (true), cancel
 * ('Cancel'), save ('Save'), cancelHref, saveHref, pressed}
 */
function keypadModal(opts) {
  const o = opts || {};
  const rows = [['1', '2', '3'], ['4', '5', '6'], ['7', '8', '9'], ['.', '0', 'Del'], ['-', o.cancel || 'Cancel', o.save || 'Save']];
  const keyH = 65;
  const keys = rows.map((r, ri) => '<div style="display:flex;gap:8px;height:' + keyH + 'px">' + r.map((k, ci) => {
    const last = ri === 4;
    const off = (k === '.' && o.decimal === false) || (k === '-' && last && !o.signed);
    const blue = last && ci === 2;
    const href = last && ci === 1 ? o.cancelHref : blue ? o.saveHref : null;
    return tap(off ? null : href, 'flex:1 1 0;min-width:0;display:flex;align-items:center;justify-content:center;padding:0;border-radius:12px;' + fs(24) +
      'background:' + (blue ? T.accent : o.pressed === k ? T.muted : T.control) + ';color:' + T.text + ';' + (off ? 'opacity:0.4;' : ''),
      esc(k), k === '-' ? 'Minus' : null);
  }).join('') + '</div>').join('');
  return modal(
    caption(o.title || 'Value') +
    '<div style="display:flex">' + textField(o.value, { placeholder: o.placeholder || '0', caret: true }) + '</div>' +
    '<div style="' + fs(18) + 'min-height:22px;color:' + (o.error ? T.alarm : T.muted) + '">' + esc(o.error || o.hint || '') + '</div>' +
    '<div style="display:flex;flex-direction:column;gap:8px;flex:none">' + keys + '</div>',
    { w: 440, gap: 10 });
}

// ------------------------------------------------------------------- radar

// One scope geometry for every radar state (Main, Detail, Tracking, Alert), so
// nothing moves when an alert starts or ends. The ring clears the banner strip
// (y 28 to 74) at the top and the edge bar (12 to 20 px in from the glass) all
// round; the compass letters sit inside the ring for the same reason.
const SCOPE = { size: 600, cx: 300, cy: 314, r: 234 };
// The banner on the radar screen is at most this wide, so the feed status at
// the top left of the scope and the clock at the top right stay readable.
const RADAR_BANNER_W = 560;
// The settings handle on the radar screen sits 9 px higher than
// SigenStorPanel's, to stay clear of the edge bar's bottom stroke.
const RADAR_HANDLE_Y = 564;

/** Ring spacing in nm for a range: 3 to 5 rings. */
function ringStep(rangeNm) {
  const steps = [1, 2, 5, 10, 20, 25, 50, 100];
  for (const s of steps) if (rangeNm / s <= 5) return s;
  return 100;
}

function hit(a, b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

/**
 * The radar scope as one <svg> (north up, Home at the centre).
 * opts:
 *   traffic      aircraft array (default: all of data.traffic)
 *   rangeNm      range of the outer ring (default 50)
 *   selectedHex  aircraft drawn with the blue ring and a short trail
 *   onlyHex      tracking mode: draw only this aircraft
 *   trackLine    true (use data.history of onlyHex/selectedHex, 30 min) or an
 *                array of {lat, lon, alt}: the full track, coloured by altitude
 *   showSweep    draw the sweep wedge (default false); sweepDeg sets its angle
 *   alertHex     aircraft drawn with the red alert rings
 *   alertNm      draw the alert range as a dashed red ring with its label
 *   showRings, showCoast, showAirports, showLabels  (all default true)
 *   trails       off | short | medium | long for all traffic (default short)
 *   hints        [{brg, label}] direction hints on the outer ring (tracking)
 *   home         {lat, lon, label} (default data.HOME)
 *   avoid        extra [{x, y, w, h}] boxes labels must keep clear of
 */
function scope(opts) {
  const o = opts || {};
  const S = SCOPE.size, cx = SCOPE.cx, cy = SCOPE.cy, R = SCOPE.r;
  const range = o.rangeNm || 50;
  const home = o.home || D.HOME;
  const P = (pt) => D.project(pt, home, range, R, cx, cy);
  const on = (v) => v !== false;
  const f1 = (v) => v.toFixed(1);
  let all = o.traffic || D.traffic;
  if (o.onlyHex) all = all.filter((a) => a.hex === o.onlyHex);
  const inView = (p, m) => p.x > -m && p.x < S + m && p.y > -m && p.y < S + m;
  // Where text may go: inside the edge bar, and off the panel edge.
  const B = { x0: 26, y0: 26, x1: S - 6, y1: 574 };
  const outside = (b) => b.x < B.x0 || b.y < B.y0 || b.x + b.w > B.x1 || b.y + b.h > B.y1;
  // The scope's own controls and the banner strip.
  const fixed = [
    { x: 20, y: 20, w: 216, h: 62, p: 60 }, { x: 236, y: 20, w: 364, h: 58, p: 60 },
    { x: 24, y: 500, w: 212, h: 72, p: 60 }, { x: 384, y: 508, w: 216, h: 68, p: 60 },
  ].concat((o.avoid || []).map((b) => Object.assign({ p: 60 }, b)));
  const taken = fixed.slice();
  const halo = ' stroke="#000" stroke-width="3" paint-order="stroke"';
  const compass = [];
  let g = '';

  // Sweep
  if (o.showSweep) {
    const a0 = o.sweepDeg == null ? 62 : o.sweepDeg;
    const pt = (deg, r) => f1(cx + r * Math.sin(deg * Math.PI / 180)) + ',' + f1(cy - r * Math.cos(deg * Math.PI / 180));
    for (let i = 0; i < 12; i++) {
      const a = a0 - i * 5;
      g += '<path d="M' + cx + ',' + cy + ' L' + pt(a - 5.2, R) + ' A' + R + ',' + R + ' 0 0 1 ' + pt(a, R) + ' Z" fill="' + T.good + '" opacity="' + (0.13 * Math.pow(1 - i / 12, 1.6)).toFixed(3) + '"></path>';
    }
    g += '<path d="M' + cx + ',' + cy + ' L' + pt(a0, R) + '" stroke="' + T.good + '" stroke-width="1.5" opacity="0.55"></path>';
  }

  // Coastline
  if (on(o.showCoast)) {
    for (const c of D.COASTLINE) {
      const pts = c.points.map(P);
      if (!pts.some((p) => inView(p, 300))) continue;
      g += '<path d="M' + pts.map((p) => f1(p.x) + ',' + f1(p.y)).join(' L') + '" fill="none" stroke="' + T.coast + '" stroke-width="1.5" stroke-linejoin="round" stroke-linecap="round"></path>';
    }
  }

  // The alert range: a dashed red ring (its label is drawn further down)
  let alertLabel = '';
  if (o.alertNm && o.alertNm < range) {
    const r = (o.alertNm / range) * R;
    const text = 'ALERT ' + o.alertNm + ' nm';
    const w = textWidth(text, 14) + 14, lx = cx, ly = cy + r + 15;
    g += '<circle cx="' + cx + '" cy="' + cy + '" r="' + f1(r) + '" fill="' + T.alarm + '" fill-opacity="0.05" stroke="' + T.alarm + '" stroke-width="2" stroke-dasharray="7 6"></circle>';
    alertLabel = '<rect x="' + f1(lx - w / 2) + '" y="' + f1(ly - 10) + '" width="' + f1(w) + '" height="20" rx="6" fill="' + T.bannerRed + '"></rect>' +
      '<text x="' + f1(lx) + '" y="' + f1(ly + 5) + '" text-anchor="middle" font-size="14" fill="' + T.alarm + '">' + text + '</text>';
    taken.push({ x: lx - w / 2 - 4, y: ly - 14, w: w + 8, h: 28, p: 80 });
  }

  // Rings, cross-hair, compass ticks and letters. Every ring is labelled on
  // the south-east diagonal, the outer one with the unit; aircraft labels keep
  // clear of the ring labels, never the other way round.
  if (on(o.showRings)) {
    const step = ringStep(range);
    g += '<path d="M' + cx + ',' + (cy - R) + ' V' + (cy + R) + ' M' + (cx - R) + ',' + cy + ' H' + (cx + R) + '" stroke="' + T.card + '" stroke-width="1"></path>';
    for (let d = step; d <= range + 0.001; d += step) {
      const r = (d / range) * R;
      const outer = d + step > range + 0.001;
      g += '<circle cx="' + cx + '" cy="' + cy + '" r="' + f1(r) + '" fill="none" stroke="' + (outer ? T.control : T.hairline) + '" stroke-width="' + (outer ? 1.5 : 1) + '"></circle>';
    }
    let ticks = '';
    for (let a = 0; a < 360; a += 10) {
      const s = Math.sin(a * Math.PI / 180), c = Math.cos(a * Math.PI / 180), len = a % 30 === 0 ? 8 : 4;
      ticks += 'M' + f1(cx + R * s) + ',' + f1(cy - R * c) + ' L' + f1(cx + (R + len) * s) + ',' + f1(cy - (R + len) * c) + ' ';
    }
    g += '<path d="' + ticks.trim() + '" stroke="' + T.control + '" stroke-width="1.5"></path>';
    for (let d = step; d <= range + 0.001; d += step) {
      const r = (d / range) * R;
      const outer = d + step > range + 0.001;
      const text = outer ? d + ' nm' : String(d);
      const w = textWidth(text, 14) + 10;
      const lx = cx + r * Math.SQRT1_2 - (outer ? w / 2 - 6 : 0), ly = cy + r * Math.SQRT1_2 - (outer ? 6 : 0);
      g += '<rect x="' + f1(lx - w / 2) + '" y="' + f1(ly - 9) + '" width="' + f1(w) + '" height="18" fill="#000"></rect>' +
        '<text x="' + f1(lx) + '" y="' + f1(ly + 5) + '" text-anchor="middle" font-size="14" fill="' + T.muted + '">' + text + '</text>';
      taken.push({ x: lx - w / 2 + 3, y: ly - 6, w: w - 6, h: 12, p: 30 });
    }
    const card = [['N', cx, cy - R + 18], ['E', cx + R - 16, cy], ['S', cx, cy + R - 17], ['W', cx - R + 16, cy]];
    for (const [t, x, y] of card) {
      const html = '<text x="' + f1(x) + '" y="' + f1(y + 5) + '" text-anchor="middle" font-size="14" fill="' + (t === 'N' ? T.text : T.muted) + '"' + halo + '>' + t + '</text>';
      const box = { x: x - 7, y: y - 7, w: 14, h: 14, p: t === 'N' ? 40 : 6, compass: true };
      // N always shows; E, S and W give way to an aircraft or its label.
      if (t === 'N') g += html; else compass.push({ box, html });
      taken.push(box);
    }
  }

  // Airports: a marker and its code together, the code on the right or, when
  // that is taken, on the left. Chosen again once the aircraft labels are down.
  const airports = [];
  if (on(o.showAirports)) {
    for (const k of Object.keys(D.AIRPORTS)) {
      const ap = D.AIRPORTS[k];
      if (!ap.map) continue;
      const p = P(ap);
      const mark = { x: p.x - 7, y: p.y - 7, w: 14, h: 14 };
      if (outside(mark) || fixed.some((b) => hit(mark, b))) continue;
      const w = textWidth(ap.iata, 14) + 4;
      const sides = [{ x: p.x + 8, y: p.y - 8, w, h: 16, end: false }, { x: p.x - 8 - w, y: p.y - 8, w, h: 16, end: true }];
      const free = (b) => !outside(b) && !taken.some((t) => hit(b, t));
      const side = sides.find(free);
      if (!side) continue;
      const entry = { p, iata: ap.iata, sides, side };
      airports.push(entry);
      taken.push(Object.assign({ p: 8, ap: ap.iata }, side), Object.assign({ p: 15, ap: ap.iata }, mark));
    }
  }

  g += '\u0001' + alertLabel;

  // Home
  g += '<circle cx="' + cx + '" cy="' + cy + '" r="8" fill="none" stroke="' + T.text + '" stroke-width="1.5" opacity="0.45"></circle>' +
    '<circle cx="' + cx + '" cy="' + cy + '" r="3" fill="' + T.text + '"></circle>' +
    '<text x="' + (cx - 12) + '" y="' + (cy + 20) + '" text-anchor="end" font-size="14" fill="' + T.text + '"' + halo + '>' + esc(home.label || 'Home') + '</text>';
  taken.push({ x: cx - 62, y: cy + 6, w: 52, h: 18, p: 30 }, { x: cx - 9, y: cy - 9, w: 18, h: 18, p: 8 });

  // Direction hints (tracking): a chevron on the ring with a label inside it
  for (const h of (o.hints || [])) {
    const s = Math.sin(h.brg * Math.PI / 180), c = Math.cos(h.brg * Math.PI / 180);
    const px = cx + (R - 2) * s, py = cy - (R - 2) * c;
    const text = String(h.label);
    const w = textWidth(text, 14) + 14;
    const inset = R - 26 - (w / 2) * Math.abs(s) - 10 * Math.abs(c);
    const lx = cx + inset * s, ly = cy - inset * c;
    const bx = Math.max(B.x0, Math.min(B.x1 - w, lx - w / 2)), by = Math.max(B.y0, Math.min(B.y1 - 20, ly - 10));
    g += '<path transform="translate(' + f1(px) + ' ' + f1(py) + ') rotate(' + f1(h.brg) + ')" d="M-8,7 L0,-5 L8,7" fill="none" stroke="' + T.text + '" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"></path>' +
      '<rect x="' + f1(bx) + '" y="' + f1(by) + '" width="' + f1(w) + '" height="20" rx="6" fill="' + T.bannerInfo + '"></rect>' +
      '<text x="' + f1(bx + w / 2) + '" y="' + f1(by + 15) + '" text-anchor="middle" font-size="14" fill="' + T.text + '">' + esc(text) + '</text>';
    taken.push({ x: bx, y: by, w, h: 20, p: 30 });
  }

  // Trails and the track line
  const focusHex = o.onlyHex || o.selectedHex;
  const trailMin = { off: 0, short: 0.75, medium: 2, long: 5 }[o.trails || 'short'];
  const segs = (hist, width, opacity) => {
    let s = '';
    for (let i = 0; i < hist.length - 1; i++) {
      const a = P(hist[i]), b = P(hist[i + 1]);
      s += '<path d="M' + f1(a.x) + ',' + f1(a.y) + ' L' + f1(b.x) + ',' + f1(b.y) + '" stroke="' + altBand(hist[i + 1].alt <= 0 ? -1 : hist[i + 1].alt) + '" stroke-width="' + width + '" stroke-linecap="round" opacity="' + opacity + '"></path>';
    }
    return s;
  };
  for (const ac of all) {
    if (ac.ground) continue;
    const focus = ac.hex === focusHex;
    if (focus && o.trackLine) continue;
    const mins = focus ? Math.max(3, trailMin) : trailMin;
    if (!mins) continue;
    const pts = D.history(ac, mins).map(P);
    g += '<path d="M' + pts.map((p) => f1(p.x) + ',' + f1(p.y)).join(' L') + '" fill="none" stroke="' + altColour(ac) + '" stroke-width="' + (focus ? 2.5 : 1.5) + '" stroke-linecap="round" stroke-linejoin="round" opacity="' + (focus ? 0.9 : 0.45) + '"></path>';
  }
  if (o.trackLine && focusHex) {
    const hist = Array.isArray(o.trackLine) ? o.trackLine : D.history(focusHex, 30);
    if (hist.length) {
      const p0 = P(hist[0]);
      g += segs(hist, 3, 1) + '<circle cx="' + f1(p0.x) + '" cy="' + f1(p0.y) + '" r="4" fill="#000" stroke="' + T.text + '" stroke-width="2"></circle>';
    }
  }

  // Aircraft, nearest drawn last, the focus aircraft on top
  const list = all.map((ac) => ({ ac, p: P(ac) })).filter((e) => inView(e.p, 0))
    .sort((a, b) => (a.ac.hex === focusHex) - (b.ac.hex === focusHex) || b.p.dist - a.p.dist);
  for (const e of list) taken.push({ x: e.p.x - 12, y: e.p.y - 12, w: 24, h: 24, p: 45, dart: true, own: e.ac.hex }, { x: e.p.x - 22, y: e.p.y - 22, w: 44, h: 44, p: 4, own: e.ac.hex });
  let marks = '', labels = '';
  const order = list.slice().sort((a, b) => (b.ac.hex === focusHex) - (a.ac.hex === focusHex) || (b.ac.hex === o.alertHex) - (a.ac.hex === o.alertHex) || a.p.dist - b.p.dist);
  const placed = {};
  // Distance from a point to the nearest edge of a box.
  const gap = (b, x, y) => Math.hypot(Math.max(b.x - x, 0, x - (b.x + b.w)), Math.max(b.y - y, 0, y - (b.y + b.h)));
  if (on(o.showLabels)) {
    for (const e of order) {
      const ac = e.ac, x = e.p.x, y = e.p.y;
      const l1 = ac.callsign, l2 = fmtFL(ac);
      const w1 = textWidth(l1, 14), w2 = textWidth(l2, 14);
      const tagW = ac.military ? 39 : 0;
      const arrowW = Math.abs(ac.vs) >= 150 ? 12 : 0;
      const w = Math.max(w1 + tagW, w2 + arrowW) + 4, h = 34;
      const big = ac.hex === focusHex || ac.hex === o.alertHex ? 10 : 0;
      const alertBig = ac.hex === o.alertHex ? 8 : 0;
      const cands = [];
      for (const far of [0, 20, 40]) {
        const dx = 14 + big + alertBig + far, dy = 12 + big + alertBig + far;
        cands.push(
          { x: x + dx, y: y - 17, end: false, far }, { x: x - dx - w, y: y - 17, end: true, far },
          { x: x + 8 + far, y: y - dy - h, end: false, far }, { x: x + 8 + far, y: y + dy, end: false, far },
          { x: x - 8 - far - w, y: y - dy - h, end: true, far }, { x: x - 8 - far - w, y: y + dy, end: true, far },
          { x: x - w / 2, y: y - dy - 2 - h, end: false, far }, { x: x - w / 2, y: y + dy + 2, end: false, far });
      }
      if (ac.track > 180) for (const i of [0, 8, 16]) { const t = cands[i]; cands[i] = cands[i + 1]; cands[i + 1] = t; }
      let best = null, bestScore = 1e9;
      cands.forEach((c, i) => {
        const box = { x: c.x - 2, y: c.y + 2, w: w + 4, h: h - 2 };
        let score = i * 0.2 + c.far * 0.3;
        if (outside({ x: c.x, y: c.y, w, h })) score += 80;
        for (const t of taken) if (hit(box, t) && t.own !== ac.hex) score += t.p || 12;
        // Two labels stacked tight against each other are hard to tell apart.
        const wide = { x: box.x + 3, y: box.y - 8, w: box.w - 6, h: box.h + 16 };
        for (const t of taken) if (t.label && hit(wide, t)) score += 20;
        // A label that is nearer to somebody else's symbol than to its own
        // reads as belonging to the wrong aircraft.
        const mine = gap(box, x, y);
        for (const other of list) if (other.ac.hex !== ac.hex && gap(box, other.p.x, other.p.y) < mine + 4) score += 12;
        if (score < bestScore) { bestScore = score; best = c; }
      });
      taken.push({ x: best.x, y: best.y + 2, w, h: h - 2, p: 100, label: true });
      placed[ac.hex] = { c: best, w, w1, w2, tagW, arrowW, l1, l2, big: big + alertBig };
    }
  }
  for (const e of list) {
    const ac = e.ac, x = e.p.x, y = e.p.y;
    marks += '<g transform="translate(' + f1(x) + ' ' + f1(y) + ')">' + glyphShape(ac, { selected: ac.hex === o.selectedHex && !o.onlyHex, alert: ac.hex === o.alertHex }) + '</g>';
    const pl = placed[ac.hex];
    if (!pl) continue;
    const c = pl.c;
    const x1 = c.end ? c.x + pl.w - 2 - pl.w1 - pl.tagW : c.x + 2;
    const x2 = c.end ? c.x + pl.w - 2 - pl.w2 - pl.arrowW : c.x + 2;
    // A leader line whenever the label stands off from its symbol.
    const ex = Math.max(c.x, Math.min(c.x + pl.w, x)), ey = Math.max(c.y + 4, Math.min(c.y + 30, y));
    const len = Math.hypot(ex - x, ey - y) || 1;
    const start = 13 + pl.big * 1.6;
    if (len > 16 + pl.big && len - start - 3 > 3) {
      labels += '<path d="M' + f1(x + (ex - x) * start / len) + ',' + f1(y + (ey - y) * start / len) + ' L' + f1(ex - (ex - x) * 3 / len) + ',' + f1(ey - (ey - y) * 3 / len) + '" stroke="' + T.muted + '" stroke-width="1.2"></path>';
    }
    labels += '<text x="' + f1(x1) + '" y="' + f1(c.y + 14) + '" font-size="14" fill="' + T.text + '"' + halo + '>' + esc(pl.l1) + '</text>';
    if (ac.military) {
      const tx = x1 + pl.w1 + 5;
      labels += '<rect x="' + f1(tx) + '" y="' + f1(c.y + 1) + '" width="34" height="16" rx="4" fill="' + T.military + '"></rect>' +
        '<text x="' + f1(tx + 17) + '" y="' + f1(c.y + 14) + '" text-anchor="middle" font-size="14" fill="#000">MIL</text>';
    }
    labels += '<text x="' + f1(x2) + '" y="' + f1(c.y + 31) + '" font-size="14" fill="' + T.muted + '"' + halo + '>' + esc(pl.l2) + '</text>';
    if (pl.arrowW) {
      const ax = x2 + pl.w2 + 7, ay = c.y + 26, up = ac.vs > 0;
      labels += '<path d="M' + f1(ax) + ',' + f1(ay + (up ? 5 : -5)) + ' V' + f1(ay + (up ? -5 : 5)) + ' M' + f1(ax - 3.5) + ',' + f1(ay + (up ? -1.5 : 1.5)) + ' L' + f1(ax) + ',' + f1(ay + (up ? -5 : 5)) + ' L' + f1(ax + 3.5) + ',' + f1(ay + (up ? -1.5 : 1.5)) + '" fill="none" stroke="' + T.muted + '" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"></path>';
    }
  }
  g += marks + labels;

  // Airport codes, now that the traffic is down: move a code that an aircraft
  // or its label has landed on to the other side, or leave the airport out.
  let apHtml = '';
  for (const a of airports) {
    const clash = (b) => outside(b) || taken.some((t) => t.ap !== a.iata && (t.label || t.dart || t.p >= 25) && hit(b, t));
    let side = a.side;
    if (clash(side)) side = a.sides.find((s) => !clash(s));
    if (!side) continue;
    const p = a.p;
    apHtml += '<rect x="' + f1(p.x - 3.5) + '" y="' + f1(p.y - 3.5) + '" width="7" height="7" transform="rotate(45 ' + f1(p.x) + ' ' + f1(p.y) + ')" fill="#000" stroke="' + T.muted + '" stroke-width="1.5"></rect>' +
      '<text x="' + f1(side.end ? side.x + side.w - 3 : side.x + 3) + '" y="' + f1(p.y + 5) + '"' + (side.end ? ' text-anchor="end"' : '') + ' font-size="14" fill="' + T.muted + '"' + halo + '>' + a.iata + '</text>';
  }
  apHtml += compass.filter((c) => !taken.some((t) => (t.label || t.dart) && hit(c.box, t))).map((c) => c.html).join('');
  g = g.replace('\u0001', apHtml);

  return '<svg role="img" aria-label="Radar scope, ' + range + ' nautical miles" width="' + S + '" height="' + S + '" viewBox="0 0 ' + S + ' ' + S + '" style="display:block;position:absolute;left:0;top:0;font-family:' + FONT + ';font-weight:500">' + g + '</svg>';
}

/** The altitude key: five colour bands with their limits, 200 px wide. */
function altitudeLegend() {
  const bands = [[T.altGround, 'GND'], [T.altLow, '<5k'], [T.altMid, '<15k'], [T.altHigh, '<30k'], [T.altCruise, '30k+']];
  return '<div style="display:flex;gap:2px;width:200px">' + bands.map((b) =>
    '<div style="flex:1 1 0;text-align:center"><div style="height:6px;border-radius:3px;background:' + b[0] + '"></div>' +
    '<div style="margin-top:5px;' + fs(14) + 'color:' + T.muted + '">' + esc(b[1]) + '</div></div>').join('') + '</div>';
}

/**
 * The controls that sit over the 600x600 scope, each on a black backing so
 * the coastline never runs through them: feed status (top left, with an
 * optional note under it), round range -/+ buttons with the range label
 * between them (bottom left) and the altitude legend (bottom right).
 * opts: {rangeNm, rangeText (overrides "50 nm"), rangeSub (e.g. 'Auto'),
 * feed ('adsb.fi · 2 s'; null hides it), feedTone (good), legend (true), note
 * ('20 others hidden'), minusHref, plusHref, buttons (true)}
 */
function scopeChrome(opts) {
  const o = opts || {};
  const back = 'background:rgba(0,0,0,0.82);';
  let out = '';
  if (o.feed !== null) {
    out += '<div style="position:absolute;left:24px;top:24px;padding:4px 10px 4px 8px;border-radius:12px;' + back + 'white-space:nowrap">' +
      status(o.feed || 'adsb.fi · 2 s', o.feedTone || 'good', { colour: T.muted }) +
      (o.note ? '<div style="margin-top:4px;padding-left:16px;' + fs(18) + 'color:' + T.muted + '">' + esc(o.note) + '</div>' : '') + '</div>';
  }
  if (o.legend !== false) out += '<div style="position:absolute;left:386px;top:512px;padding:6px;border-radius:10px;' + back + '">' + altitudeLegend() + '</div>';
  if (o.buttons !== false) {
    out += '<div style="position:absolute;left:28px;top:504px;width:204px;height:64px;border-radius:32px;' + back + '"></div>' +
      roundButton({ x: 32, y: 508, icon: 'minus', href: o.minusHref, label: 'Range in' }) +
      '<div style="position:absolute;left:88px;top:508px;width:84px;height:56px;display:flex;flex-direction:column;align-items:center;justify-content:center;white-space:nowrap">' +
      (o.rangeSub ? txt(o.rangeSub, 18, T.muted) : '') + txt(o.rangeText || (o.rangeNm || 50) + ' nm', 20) + '</div>' +
      roundButton({ x: 172, y: 508, icon: 'plus', href: o.plusHref, label: 'Range out' });
  }
  return out;
}

/**
 * Scope plus its controls in the left 600x600 square. Takes every option of
 * scope() and scopeChrome(); `over` is extra HTML drawn on top (positions are
 * relative to the square). `aircraftHref` adds an invisible 56 px tap target
 * over each aircraft: a screen name, or a function (aircraft) => screen name.
 */
function scopePanel(opts) {
  const o = opts || {};
  let taps = '';
  if (o.aircraftHref) {
    const S = SCOPE.size;
    let all = o.traffic || D.traffic;
    if (o.onlyHex) all = all.filter((a) => a.hex === o.onlyHex);
    for (const ac of all) {
      const p = D.project(ac, o.home || D.HOME, o.rangeNm || 50, SCOPE.r, SCOPE.cx, SCOPE.cy);
      if (p.x < 28 || p.y < 28 || p.x > S - 28 || p.y > S - 28) continue;
      const to = typeof o.aircraftHref === 'function' ? o.aircraftHref(ac) : o.aircraftHref;
      taps += '<a href="' + link(to) + '" aria-label="' + esc(ac.callsign) + '" style="position:absolute;left:' + Math.round(p.x - 28) + 'px;top:' + Math.round(p.y - 28) + 'px;width:56px;height:56px;border-radius:28px"></a>';
    }
  }
  return '<div style="position:absolute;left:0;top:0;width:600px;height:600px;overflow:hidden;background:#000">' +
    scope(o) + taps + scopeChrome(o) + (o.over || '') + '</div>';
}

// -------------------------------------------------------------- right panel

/** The 424 px panel at the right of the scope. opts: {bg, style} */
function sidePanel(inner, opts) {
  const o = opts || {};
  return '<div style="position:absolute;left:600px;top:0;width:424px;height:600px;box-sizing:border-box;border-left:1px solid ' + T.hairline + ';background:' + (o.bg || T.bg) + ';overflow:hidden;' + (o.style || '') + '">' + inner + '</div>';
}

/**
 * Panel header (84 px): a 28 px title with an 18 px muted line under it, and
 * optional right-hand HTML on each line. opts: {title, sub, right, rightSub,
 * h, left (HTML placed before the text, e.g. a round Back button)}
 */
function panelHeader(opts) {
  const o = opts || {};
  return '<div style="box-sizing:border-box;height:' + (o.h || 84) + 'px;padding:0 20px;display:flex;align-items:center;gap:14px;border-bottom:1px solid ' + T.hairline + '">' +
    (o.left || '') +
    '<div style="flex:1 1 0;min-width:0">' +
    '<div style="display:flex;justify-content:space-between;align-items:baseline;gap:12px;white-space:nowrap"><span style="' + fs(28) + 'overflow:hidden;text-overflow:ellipsis">' + esc(o.title || '') + '</span>' + (o.right || '') + '</div>' +
    (o.sub != null || o.rightSub ? '<div style="display:flex;justify-content:space-between;align-items:baseline;gap:12px;white-space:nowrap;margin-top:2px">' + txt(o.sub || '', 18, T.muted, { style: 'overflow:hidden;text-overflow:ellipsis;' }) + (o.rightSub || '') + '</div>' : '') +
    '</div></div>';
}

/** "LGW [arrow] EDI" in codes only; '' when the route is not known. */
function routeCodes(ac, colour) {
  if (!ac.route) return '';
  return esc(ac.route.from.iata) + ' ' + arrow('right', 12, colour || T.muted) + ' ' + esc(ac.route.to.iata);
}

/**
 * Route with city names: "LHR London [arrow] JFK New York". Codes in the
 * text colour, cities muted. opts: {size (20), empty ('Route not known')}
 */
function routeLine(ac, opts) {
  const o = opts || {};
  const size = o.size || 20;
  if (!ac.route) return '<div style="' + fs(size) + 'color:' + T.muted + '">' + esc(o.empty || 'Route not known') + '</div>';
  const end = (a) => '<span style="color:' + T.text + '">' + esc(a.iata) + '</span> <span style="color:' + T.muted + '">' + esc(a.city) + '</span>';
  return '<div style="' + fs(size) + 'white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' + end(ac.route.from) +
    ' <span style="padding:0 4px">' + arrow('right', Math.round(size * 0.8), T.text) + '</span> ' + end(ac.route.to) + '</div>';
}

/**
 * One aircraft row for the list: 64 px high. Dart, callsign (with a MIL tag
 * when military), type and route line, altitude over ground speed with a
 * fixed 16 px slot for the climb/descend arrow (so every "ft" lines up),
 * distance over bearing. The text stops 32 px short of the glass edge, clear
 * of the edge bar. opts: {href, selected, alert}
 */
function listRow(ac, opts) {
  const o = opts || {};
  const sub = esc(ac.type) + (ac.route ? ' · ' + routeCodes(ac) : ' · ' + esc(ac.operatorShort || ac.operator));
  const inner =
    '<span style="width:32px;flex:none;display:flex;justify-content:center">' + glyph(ac, { size: 32 }) + '</span>' +
    '<span style="flex:1 1 0;min-width:0;display:block;padding-left:8px">' +
      '<span style="display:flex;align-items:center;gap:8px;' + fs(20) + 'color:' + (o.alert ? T.alarm : T.text) + '">' + esc(ac.callsign) + (ac.military ? tag('MIL') : '') + (ac.emergency ? tag(ac.squawk, T.alarm) : '') + '</span>' +
      '<span style="display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;' + fs(14) + 'color:' + T.muted + '">' + sub + '</span></span>' +
    '<span style="width:100px;flex:none;display:block;white-space:nowrap;margin-right:16px">' +
      '<span style="display:flex;align-items:center;justify-content:flex-end;' + fs(18) + 'line-height:24px;color:' + T.text + '">' + esc(fmtAlt(ac)) +
        '<span style="width:16px;flex:none;display:flex;justify-content:flex-end">' + vsArrow(ac.vs, 14, T.text) + '</span></span>' +
      '<span style="display:block;text-align:right;padding-right:16px;' + fs(14) + 'color:' + T.muted + '">' + esc(fmtSpeed(ac.gs)) + '</span></span>' +
    '<span style="width:70px;flex:none;display:block;text-align:right;white-space:nowrap">' +
      '<span style="display:block;' + fs(20) + 'color:' + T.text + '">' + esc(fmtDist(ac.dist)) + '</span>' +
      '<span style="display:block;' + fs(14) + 'color:' + T.muted + '">' + esc(D.compass(ac.brg) + ' ' + fmtBrg(ac.brg)) + '</span></span>';
  const s = 'display:flex;align-items:center;width:100%;height:64px;padding:0 32px 0 8px;text-align:left;color:' + T.text + ';' +
    'border-bottom:1px solid ' + T.hairline + ';background:' + (o.selected ? T.card : o.alert ? T.bannerRed : 'transparent') + ';';
  return tap(o.href, s, inner);
}

/** A thin scroll indicator at the right edge of a list. All in px within the panel. */
function scrollBar(top, height, thumbTop, thumbH) {
  return '<div style="position:absolute;right:24px;top:' + (top + thumbTop) + 'px;width:4px;height:' + thumbH + 'px;border-radius:2px;background:' + T.control + '"></div>';
}

/**
 * Photo area for the detail card (376x212, radius 14).
 * opts: {state: photo | loading | none, credit ('Photo: [photographer] ·
 * planespotters.net'), w, h, colour (tints the stand-in silhouette)}
 * photo = the neutral silhouette stand-in with the credit strip.
 */
function photoBox(opts) {
  const o = opts || {};
  const w = o.w || 376, h = o.h || 212, st = o.state || 'photo';
  const base = 'position:relative;flex:none;width:' + w + 'px;height:' + h + 'px;border-radius:14px;overflow:hidden;display:flex;align-items:center;justify-content:center;';
  if (st === 'loading') {
    return '<div style="' + base + 'background:' + T.card + ';flex-direction:column;gap:14px">' + silhouette(Math.round(w * 0.5), T.hairline) +
      txt('Finding a photo...', 18, T.muted) + '</div>';
  }
  if (st === 'none') {
    return '<div style="' + base + 'background:' + T.card + ';flex-direction:column;gap:14px">' + silhouette(Math.round(w * 0.5), T.control) +
      txt('No photo of this aircraft', 18, T.muted) + '</div>';
  }
  return '<div style="' + base + 'background:linear-gradient(180deg,#22303F 0%,#3A4654 58%,#2A2C30 58%,#1C1C1E 100%)">' +
    '<div style="margin-top:-8px">' + silhouette(Math.round(w * 0.72), o.colour || '#C7C7CC') + '</div>' +
    '<div style="position:absolute;left:0;right:0;bottom:0;padding:5px 12px;background:rgba(0,0,0,0.6);' + fs(14) + 'color:' + T.text + ';white-space:nowrap;overflow:hidden;text-overflow:ellipsis">' +
    esc(o.credit || 'Photo: [photographer] · planespotters.net') + '</div></div>';
}

/**
 * One reading: a 14 px capital label over a value. opts: {unit (muted, after
 * the value), size (24), colour, extra (HTML after the value, e.g. vsArrow)}
 */
function statCell(name, value, opts) {
  const o = opts || {};
  return '<div style="min-width:0">' + caption(name, { size: 14, spacing: 1 }) +
    '<div style="white-space:nowrap;' + fs(o.size || 24) + 'color:' + (o.colour || T.text) + '">' + esc(value) +
    (o.unit ? '<span style="' + fs(14) + 'color:' + T.muted + '"> ' + esc(o.unit) + '</span>' : '') + (o.extra ? ' ' + o.extra : '') + '</div></div>';
}

/** A grid of statCell()s. cells: HTML strings. opts: {cols (3), gap ('14px 12px'), style} */
function statGrid(cells, opts) {
  const o = opts || {};
  return '<div style="display:grid;grid-template-columns:repeat(' + (o.cols || 3) + ',1fr);gap:' + (o.gap || '14px 12px') + ';' + (o.style || '') + '">' + cells.join('') + '</div>';
}

/** The six detail readings for an aircraft: ALT, SPEED, V/S, HEADING, SQUAWK, DISTANCE. */
function aircraftStats(ac, opts) {
  return statGrid([
    statCell('Alt', ac.ground ? 'Ground' : fmtInt(ac.alt), { unit: ac.ground ? '' : 'ft' }),
    statCell('Speed', fmtInt(ac.gs), { unit: 'kt' }),
    statCell('V/S', Math.abs(ac.vs) < 150 ? 'Level' : (ac.vs > 0 ? '+' : '-') + fmtInt(Math.abs(ac.vs)), { unit: Math.abs(ac.vs) < 150 ? '' : 'fpm' }),
    statCell('Heading', fmtBrg(ac.track)),
    statCell('Squawk', ac.squawk, { colour: ac.emergency ? T.alarm : T.text }),
    statCell('Distance', fmtDist(ac.dist).replace(' nm', ''), { unit: 'nm ' + D.compass(ac.brg) }),
  ], opts);
}

/**
 * Altitude-over-time profile as a small SVG. hist: data.history() output.
 * opts: {w (376), h (84), maxAlt}. The line takes the altitude colours.
 */
function altProfile(hist, opts) {
  const o = opts || {};
  const w = o.w || 376, h = o.h || 84;
  if (!hist || hist.length < 2) return svg(w, h, '0 0 ' + w + ' ' + h, '');
  const maxAgo = hist[0].ago || 1;
  const top = o.maxAlt || Math.max(5000, Math.ceil(Math.max.apply(null, hist.map((p) => p.alt)) / 5000) * 5000);
  const X = (p) => ((maxAgo - p.ago) / maxAgo) * (w - 8) + 2;
  const Y = (p) => h - 18 - (p.alt / top) * (h - 26);
  const base = h - 18;
  let s = '<path d="M1,' + base + ' H' + (w - 1) + '" stroke="' + T.hairline + '" stroke-width="1"></path>' +
    '<path d="M1,8 H' + (w - 1) + '" stroke="' + T.hairline + '" stroke-width="1" stroke-dasharray="2 5"></path>';
  s += '<path d="M' + X(hist[0]).toFixed(1) + ',' + base + ' L' + hist.map((p) => X(p).toFixed(1) + ',' + Y(p).toFixed(1)).join(' L') + ' L' + X(hist[hist.length - 1]).toFixed(1) + ',' + base + ' Z" fill="' + T.text + '" opacity="0.08"></path>';
  for (let i = 0; i < hist.length - 1; i++) {
    s += '<path d="M' + X(hist[i]).toFixed(1) + ',' + Y(hist[i]).toFixed(1) + ' L' + X(hist[i + 1]).toFixed(1) + ',' + Y(hist[i + 1]).toFixed(1) + '" stroke="' + altBand(hist[i + 1].alt <= 0 ? -1 : hist[i + 1].alt) + '" stroke-width="2.5" stroke-linecap="round"></path>';
  }
  const last = hist[hist.length - 1];
  s += '<circle cx="' + X(last).toFixed(1) + '" cy="' + Y(last).toFixed(1) + '" r="4" fill="' + T.text + '"></circle>';
  const mins = Math.round(maxAgo / 60);
  s += '<text x="1" y="' + (h - 3) + '" font-size="14" fill="' + T.muted + '">' + mins + ' min ago</text>' +
    '<text x="' + (w - 1) + '" y="' + (h - 3) + '" text-anchor="end" font-size="14" fill="' + T.muted + '">now</text>' +
    '<text x="1" y="22" font-size="14" fill="' + T.muted + '" stroke="#000" stroke-width="3" paint-order="stroke">' + fmtInt(top) + ' ft</text>';
  return '<svg role="img" aria-label="Altitude over the last ' + mins + ' minutes" width="' + w + '" height="' + h + '" viewBox="0 0 ' + w + ' ' + h + '" style="display:block;flex:none;font-family:' + FONT + ';font-weight:500">' + s + '</svg>';
}

module.exports = {
  // tokens and constants
  T, FONT, LH, W, H, TABS,
  // helpers
  esc, link, txt, tap, root, abs, svg, textWidth,
  // formatting
  fmtInt, fmtAlt, fmtFL, fmtDist, fmtBrg, fmtVs, fmtSpeed, fmtCoord, altColour, altBand,
  // small graphics
  arrow, vsArrow, chevron, glyph, glyphShape, signalBars, silhouette,
  // sheet controls
  caption, hint, label, divider, card, column, row, spacer, kv, button, confirmButton,
  slider, switchCtl, switchRow, segmented, stepper, stepperRow, textField, pill, tag, status,
  // screen chrome
  handle, roundButton, banner, toast, edgeBar,
  // settings sheet and setup
  sheetHeader, restartBar, sheet, modal, networkRow, networkPicker, keyboard, entryPanel, keypadModal,
  // radar
  SCOPE, RADAR_BANNER_W, RADAR_HANDLE_Y, ringStep, scope, altitudeLegend, scopeChrome, scopePanel,
  // right panel and detail card
  sidePanel, panelHeader, routeCodes, routeLine, listRow, scrollBar, photoBox, statCell, statGrid, aircraftStats, altProfile,
};
