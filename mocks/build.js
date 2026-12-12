#!/usr/bin/env node
'use strict';
// Builds the SkyRadar screen mock-ups.
//   docs/mocks/<file>.html          plain standalone pages (+ index.html gallery)
//   <canvas>/<file>.dc.html         Design Component canvas files
//   <canvas>/canvas.json            the canvas board layout
// Every fragment is validated first; a screen that fails is reported and left
// out, and the build exits with status 1.
//
// Usage: node mocks/build.js            (then: node mocks/shoot.js)
// The canvas directory can be moved with SKYRADAR_CANVAS_DIR.

const fs = require('fs');
const path = require('path');

const ROOT = path.resolve(__dirname, '..');
const SCREENS = path.join(__dirname, 'screens');
const OUT = path.join(ROOT, 'docs', 'mocks');
const CANVAS = process.env.SKYRADAR_CANVAS_DIR || '/tmp/claude-0/s/223265576377/scratchpad/canvas/project';
const FONT_LINK = '<link href="https://fonts.googleapis.com/css2?family=Montserrat:wght@500&display=swap" rel="stylesheet">';
const GROUPS = ['Radar', 'Settings', 'Setup'];
// Preferred order inside the groups; anything else follows alphabetically.
const ORDER = ['Main', 'Detail', 'DetailLoading', 'Tracking', 'TrackingLost', 'Alert', 'DetailMilitary', 'MainNoWifi', 'MainFeedProblem',
  'SettingsDisplay', 'SettingsDisplayRestart', 'SettingsTimeZone', 'SettingsSound', 'SettingsRadar', 'SettingsAlerts',
  'SettingsWifi', 'SettingsWifiPicker', 'SettingsData', 'SettingsDataKeypad',
  'SettingsDevice', 'SettingsDeviceArmed', 'SettingsDeviceUpdate', 'SettingsUpdating', 'SettingsAbout',
  'SetupWifi', 'SetupJoin', 'SetupJoinFailed', 'SetupLocation', 'SetupLongitude'];
const ROOT_OPEN = '<div style="width:1024px;height:600px;position:relative;overflow:hidden;background:#000;color:#F2F2F7;font-family:\'Montserrat\',sans-serif;font-weight:500">';
const VOID = new Set(['area', 'base', 'br', 'col', 'embed', 'hr', 'img', 'input', 'link', 'meta', 'source', 'track', 'wbr']);
// Glyphs the firmware fonts carry: ASCII, pound, degree, middle dot, en dash.
const FONT_OK = /^[\x20-\x7E£°·–\n]*$/;

function escAttr(s) { return String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;'); }

/** Returns a list of problems with a fragment (empty when it is clean). */
function validate(html) {
  const bad = [];
  const has = (re, msg) => { const m = html.match(re); if (m) bad.push(msg + ' near "' + html.slice(Math.max(0, m.index - 30), m.index + 50).replace(/\s+/g, ' ') + '"'); };
  if (!html.startsWith(ROOT_OPEN)) bad.push('root must be exactly: ' + ROOT_OPEN);
  has(/\{\{|\}\}/, 'contains "{{" or "}}"');
  has(/<script/i, 'contains <script');
  has(/<style/i, 'contains <style (inline style attributes only)');
  has(/<(iframe|object|embed|img|image|use|foreignObject)\b/i, 'forbidden element');
  has(/\son[a-z]+\s*=/i, 'inline event handler');
  has(/\sclass\s*=/i, 'class attribute');
  has(/data:/i, 'data: URI');
  has(/url\(/i, 'url() reference');
  has(/javascript:/i, 'javascript: URL');
  has(/\/>/, 'self-closing "/>" (close every element explicitly)');
  has(/\p{Extended_Pictographic}/u, 'emoji or pictograph');
  has(/<!--/, 'HTML comment');
  // Tags: every attribute double-quoted, every non-void element closed.
  const stack = [];
  const tagRe = /<(\/?)([a-zA-Z][a-zA-Z0-9-]*)((?:"[^"]*"|[^">])*)>/g;
  let m, last = 0, text = '';
  while ((m = tagRe.exec(html))) {
    text += html.slice(last, m.index) + '\n';
    last = tagRe.lastIndex;
    const close = m[1] === '/', name = m[2], attrs = m[3];
    if (close) {
      const top = stack.pop();
      if (top !== name) { bad.push('unbalanced tags: </' + name + '> closes <' + (top || 'nothing') + '> at offset ' + m.index); break; }
      continue;
    }
    if (!/^(\s+[a-zA-Z_:][\w:.-]*="[^"]*")*\s*$/.test(attrs)) bad.push('attribute not in name="value" form in <' + name + attrs.slice(0, 80) + '>');
    if (name === 'button' && stack.includes('a')) bad.push('<button> inside <a>');
    if (name === 'a' && stack.includes('a')) bad.push('<a> inside <a>');
    if (name === 'a' && !/\shref="[^"]+"/.test(attrs)) bad.push('<a> without href');
    if (!VOID.has(name.toLowerCase())) stack.push(name);
  }
  text += html.slice(last);
  if (stack.length) bad.push('unclosed elements: ' + stack.join(', '));
  if (/</.test(text.replace(/&lt;/g, ''))) bad.push('stray "<" in text');
  const depthOk = stack.length === 0;
  if (depthOk) {
    // The root must be the only top-level element.
    let depth = 0, tops = 0;
    tagRe.lastIndex = 0;
    while ((m = tagRe.exec(html))) {
      if (m[1] === '/') depth--; else { if (depth === 0) tops++; if (!VOID.has(m[2].toLowerCase())) depth++; }
    }
    if (tops !== 1) bad.push('fragment must have exactly one root element, found ' + tops);
  }
  const warn = [];
  const plain = text.replace(/&(amp|lt|gt|quot|#39);/g, 'x');
  if (!FONT_OK.test(plain)) {
    const odd = Array.from(new Set(Array.from(plain).filter((c) => !FONT_OK.test(c))));
    warn.push('characters the firmware fonts do not carry: ' + odd.map((c) => c + ' (U+' + c.codePointAt(0).toString(16).toUpperCase() + ')').join(', '));
  }
  return { bad, warn };
}

function plainPage(title, fragment) {
  return '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>' + escAttr(title) + ' - SkyRadar</title>\n' +
    '<meta name="viewport" content="width=1024">\n' + FONT_LINK + '\n' +
    '<style>body{margin:0;background:#111}a{color:#0A84FF;text-decoration:none}</style>\n</head>\n<body>\n' +
    fragment.replace(/\.dc\.html/g, '.html') + '\n</body>\n</html>\n';
}

function dcPage(title, fragment) {
  return '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>' + escAttr(title) + '</title>\n' +
    '<script src="./support.js"></script>\n</head>\n<body>\n<x-dc>\n<helmet>\n' + FONT_LINK + '\n<style>\nbody{margin:0}\n' +
    'a{color:#0A84FF;text-decoration:none}a:hover{color:#409CFF}\n</style>\n</helmet>\n' + fragment + '\n</x-dc>\n' +
    '<script type="text/x-dc" data-dc-script data-props=\'{"$preview":{"width":1024,"height":600}}\'>\n' +
    'class Component extends DCLogic {\nrenderVals() {\nreturn {};\n}\n}\n</script>\n</body>\n</html>\n';
}

function indexPage(groups) {
  const card = (s) => '<a href="' + s.file + '.html" style="display:block;width:320px;color:#F2F2F7">' +
    '<img src="img/' + s.file + '.png" alt="" width="320" height="188" style="display:block;border-radius:10px;border:1px solid #2C2C2E;background:#000">' +
    '<span style="display:block;margin-top:8px;font-size:18px">' + escAttr(s.title) + '</span>' +
    '<span style="display:block;font-size:14px;color:#8E8E93">' + s.file + '.html</span></a>';
  const body = groups.filter((g) => g.screens.length).map((g) =>
    '<h2 style="font-size:18px;letter-spacing:2px;text-transform:uppercase;color:#8E8E93;font-weight:500;margin:40px 0 16px">' + g.name + '</h2>' +
    '<div style="display:flex;flex-wrap:wrap;gap:24px">' + g.screens.map(card).join('') + '</div>').join('\n');
  return '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>SkyRadar screen mock-ups</title>\n' +
    '<meta name="viewport" content="width=device-width,initial-scale=1">\n' + FONT_LINK + '\n' +
    '<style>body{margin:0;padding:32px 40px 64px;background:#0E0E10;color:#F2F2F7;font-family:\'Montserrat\',sans-serif;font-weight:500}a{text-decoration:none}</style>\n' +
    '</head>\n<body>\n<h1 style="font-size:32px;font-weight:500;margin:0">SkyRadar screen mock-ups</h1>\n' +
    '<p style="font-size:18px;color:#8E8E93;margin:8px 0 0">Each screen is 1024 x 600, the size of the panel. Sample data is fictional.</p>\n' +
    '<p style="font-size:18px;color:#8E8E93;margin:8px 0 0;max-width:900px">The links in the screens work. Every airliner opens the same sample detail (BAW117) and the military aircraft opens its own; both Latitude and Longitude open the one keypad sample.</p>\n' +
    body + '\n</body>\n</html>\n';
}

function main() {
  const files = fs.readdirSync(SCREENS).filter((f) => f.endsWith('.js')).sort();
  const screens = [];
  let failed = 0;
  for (const f of files) {
    let mod;
    try {
      mod = require(path.join(SCREENS, f));
      for (const k of ['file', 'title', 'group', 'render']) if (mod[k] == null) throw new Error('missing export "' + k + '"');
      if (!/^[A-Za-z][A-Za-z0-9]*$/.test(mod.file)) throw new Error('bad file name "' + mod.file + '"');
      if (!GROUPS.includes(mod.group)) throw new Error('group must be one of ' + GROUPS.join(', '));
      const html = String(mod.render()).trim();
      const v = validate(html);
      for (const w of v.warn) console.warn('  warning ' + f + ': ' + w);
      if (v.bad.length) throw new Error('\n    - ' + v.bad.join('\n    - '));
      screens.push({ file: mod.file, title: mod.title, group: mod.group, interactive: !!mod.interactive, order: mod.order, html, src: f });
    } catch (e) {
      failed++;
      console.error('FAILED ' + f + ': ' + e.message);
    }
  }
  const dup = screens.map((s) => s.file).filter((n, i, a) => a.indexOf(n) !== i);
  if (dup.length) { failed++; console.error('FAILED duplicate screen file names: ' + dup.join(', ')); }
  // A broken screen is reported and left out; the rest are still written, so
  // people working on different screens at once do not block each other.

  const rank = (s) => { const i = ORDER.indexOf(s.file); return i < 0 ? ORDER.length : i; };
  screens.sort((a, b) => rank(a) - rank(b) || a.file.localeCompare(b.file));
  const groups = GROUPS.map((name) => ({ name, screens: screens.filter((s) => s.group === name) }));

  fs.mkdirSync(OUT, { recursive: true });
  fs.mkdirSync(CANVAS, { recursive: true });
  const known = new Set(screens.map((s) => s.file));
  const boards = {}, order = [], notes = {};
  let rowY = 0;
  for (const g of groups) {
    if (!g.screens.length) continue;
    notes[g.name.toLowerCase()] = { x: 0, y: rowY - 260, text: g.name, kind: 'title1', maxW: 1024 };
    g.screens.forEach((s, i) => {
      fs.writeFileSync(path.join(OUT, s.file + '.html'), plainPage(s.title, s.html));
      fs.writeFileSync(path.join(CANVAS, s.file + '.dc.html'), dcPage(s.title, s.html));
      const b = { x: i * (1024 + 80), y: rowY, w: 1024, h: 600, title: s.title };
      if (s.interactive) b.is_interactive = true;
      boards[s.file + '.dc.html'] = b;
      order.push(s.file + '.dc.html');
      const missing = Array.from(new Set((s.html.match(/href="([A-Za-z0-9]+)\.dc\.html"/g) || []).map((h) => h.slice(6, -9)))).filter((n) => !known.has(n));
      console.log('  ' + s.file.padEnd(18) + s.group.padEnd(10) + (s.html.length / 1024).toFixed(0).padStart(4) + ' KB' +
        (missing.length ? '   links to screens not built yet: ' + missing.join(', ') : ''));
    });
    rowY += 600 + 400;
  }
  // Main must be the first board.
  const mi = order.indexOf('Main.dc.html');
  if (mi > 0) { order.splice(mi, 1); order.unshift('Main.dc.html'); }
  const canvas = {
    v: 3, createdOnFiles: { v: 1, at: new Date().toISOString() }, title: 'SkyRadar screen mock-ups',
    launch: { view: 'canvas' }, pages: [], boards, order, notes, designSystems: [],
  };
  fs.writeFileSync(path.join(CANVAS, 'canvas.json'), JSON.stringify(canvas, null, 1) + '\n');
  fs.writeFileSync(path.join(OUT, 'index.html'), indexPage(groups));
  // Drop pages for screens that no longer exist.
  for (const dir of failed ? [] : [OUT, CANVAS]) {
    for (const f of fs.readdirSync(dir)) {
      const m = f.match(/^([A-Za-z0-9]+)(\.dc)?\.html$/);
      if (m && m[1] !== 'index' && !known.has(m[1])) fs.unlinkSync(path.join(dir, f));
    }
  }
  console.log(screens.length + ' screen(s) -> ' + path.relative(ROOT, OUT) + '/ and ' + CANVAS);
  if (failed) { console.error('\n' + failed + ' screen(s) FAILED and were left out (see above).'); process.exit(1); }
}

if (require.main === module) main();
module.exports = { validate };
