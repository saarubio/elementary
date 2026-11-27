const { chromium } = require('playwright');
const fs = require('fs');
// The Elementary app icon: a black hardware plate, a cream panel, an LCD with the resonant
// filter curve (the synth's signature picture) and the five Factor colours as bars.
function svg(dev) {
  const W = 1024;
  // filter curve: flat, a resonant peak, then a 24 dB roll-off
  const pts = [];
  for (let i = 0; i <= 200; i++) {
    const x = i / 200;                       // 0..1 across the screen (log frequency)
    const r = Math.pow(10, (x - 0.46) * 3);  // frequency / cutoff
    const re = 1 - 6 * r * r + r * r * r * r, im = 4 * r - 4 * r * r * r; // (1+jr)^4
    const k = 3.6, dr = re + k, di = im;
    const mag = (1 + 0.3 * k) / Math.sqrt(dr * dr + di * di);
    const db = Math.max(-40, Math.min(22, 20 * Math.log10(mag)));
    pts.push([210 + x * 604, 300 + (22 - db) / 62 * 300]);
  }
  const line = pts.map((p, i) => (i ? 'L' : 'M') + p[0].toFixed(1) + ' ' + p[1].toFixed(1)).join(' ');
  const fill = line + ` L814 600 L210 600 Z`;
  const colours = ['#f3e37c', '#a9ccef', '#afe28c', '#c9b6f2', '#f5b07d'];
  const bars = colours.map((c, i) => `<rect x="${210 + i * 124}" y="700" width="108" height="92" rx="10" fill="${c}"/>`).join('');
  const devTag = dev ? `<rect x="640" y="120" width="170" height="74" rx="10" fill="#16171b"/><text x="725" y="172" font-family="Menlo, monospace" font-weight="700" font-size="46" letter-spacing="6" fill="#ece8df" text-anchor="middle">DEV</text>` : '';
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${W}" viewBox="0 0 ${W} ${W}">
  <defs><clipPath id="screen"><rect x="200" y="260" width="624" height="360" rx="24"/></clipPath></defs>
  <rect x="40" y="40" width="944" height="944" rx="210" fill="#16171b"/>
  <rect x="104" y="104" width="816" height="816" rx="160" fill="#ece8df"/>
  <circle cx="200" cy="180" r="22" fill="#cbc7bc" stroke="#16171b" stroke-width="6"/>
  <circle cx="${dev ? 560 : 824}" cy="180" r="18" fill="#f08a4b"/>
  ${devTag}
  <rect x="200" y="260" width="624" height="360" rx="24" fill="#d3dbcb" stroke="#16171b" stroke-width="14"/>
  <g clip-path="url(#screen)">
    <line x1="200" y1="${300 + 22 / 62 * 300}" x2="824" y2="${300 + 22 / 62 * 300}" stroke="#222a24" stroke-opacity="0.15" stroke-width="4"/>
    <path d="${fill}" fill="#b9c2b1"/>
    <path d="${line}" fill="none" stroke="#222a24" stroke-width="16" stroke-linejoin="round" stroke-linecap="round"/>
  </g>
  ${bars}
</svg>`;
}
(async () => {
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1024, height: 1024 } });
  for (const dev of [false, true]) {
    const s = svg(dev);
    fs.writeFileSync(`./icon${dev ? '-dev' : ''}.svg`, s);
    await page.setContent(`<html><body style="margin:0;background:transparent">${s}</body></html>`);
    await page.screenshot({ path: `./icon${dev ? '-dev' : ''}-1024.png`, omitBackground: true, clip: { x: 0, y: 0, width: 1024, height: 1024 } });
  }
  await browser.close();
})();
