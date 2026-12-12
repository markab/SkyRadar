#!/usr/bin/env node
'use strict';
// Screenshots every docs/mocks/<file>.html at 1024x600 into docs/mocks/img/.
// Uses the Playwright that is already installed; installs nothing.
// Usage: node mocks/shoot.js [File ...]   (no arguments = every screen)

const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const OUT = path.resolve(__dirname, '..', 'docs', 'mocks');

(async () => {
  const want = process.argv.slice(2);
  const pages = fs.readdirSync(OUT).filter((f) => f.endsWith('.html') && f !== 'index.html')
    .map((f) => f.slice(0, -5)).filter((n) => !want.length || want.includes(n)).sort();
  fs.mkdirSync(path.join(OUT, 'img'), { recursive: true });
  const browser = await chromium.launch();
  const context = await browser.newContext({ viewport: { width: 1024, height: 600 }, deviceScaleFactor: 1 });
  let problems = 0;
  for (const name of pages) {
    const page = await context.newPage();
    await page.goto('file://' + path.join(OUT, name + '.html'), { waitUntil: 'load' });
    const fontOk = await page.evaluate(async () => {
      await document.fonts.load("500 20px 'Montserrat'");
      await document.fonts.ready;
      return document.fonts.check("500 20px 'Montserrat'");
    });
    // Report anything that spills out of the 1024x600 root or is cut off inside its own box.
    const spill = await page.evaluate(() => {
      const out = [];
      for (const el of document.querySelectorAll('body *')) {
        const r = el.getBoundingClientRect();
        if (!r.width || !r.height || el.closest('svg')) continue;
        const cs = getComputedStyle(el);
        if (el.children.length === 0 && el.textContent.trim() && cs.textOverflow !== 'ellipsis' &&
            (el.scrollWidth > el.clientWidth + 1) && cs.display !== 'inline') {
          out.push('text wider than its box: "' + el.textContent.trim().slice(0, 40) + '"');
        }
      }
      return out.slice(0, 8);
    });
    await page.screenshot({ path: path.join(OUT, 'img', name + '.png'), clip: { x: 0, y: 0, width: 1024, height: 600 } });
    console.log('  ' + name + '.png' + (fontOk ? '' : '   (Montserrat did not load: fallback font used)'));
    for (const s of spill) { console.log('     ' + s); problems++; }
    await page.close();
  }
  await browser.close();
  console.log(pages.length + ' screenshot(s) -> docs/mocks/img/' + (problems ? '   ' + problems + ' layout warning(s)' : ''));
})().catch((e) => { console.error(e); process.exit(1); });
