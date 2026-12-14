// Renders the brand assets: site/header-tiles.svg, docs/assets/header.png (README
// banner) and site/og-image.png. Run from the repo root: node scripts/render-brand.mjs
// Needs Playwright's Chromium and network access (Google Fonts).
import { writeFileSync } from 'node:fs';
import { chromium } from '@playwright/test';

// The background is an HEVC coding tree: 64px units split recursively down to 8px,
// more often towards the right, where the "picture" has detail. Seeded, so reruns
// give the same file.
function codingTreeSvg(width, height) {
  let seed = 265;
  const random = () => (seed = (seed * 48271) % 2147483647) / 2147483647;
  const cells = [];
  const split = (x, y, size) => {
    const detail = Math.max(0, x / width - 0.3);
    if (size > 8 && random() < detail * (size === 64 ? 1.4 : 0.9)) {
      const half = size / 2;
      for (const [dx, dy] of [[0, 0], [half, 0], [0, half], [half, half]]) {
        split(x + dx, y + dy, half);
      }
      return;
    }
    const lit = random() < detail * 0.22 ? (0.05 + random() * 0.2).toFixed(2) : 0;
    const line = (0.04 + detail * 0.3).toFixed(2);
    cells.push(
      `<rect x="${x}" y="${y}" width="${size}" height="${size}" fill="#fff" fill-opacity="${lit}" stroke="#fff" stroke-opacity="${line}"/>`,
    );
  };
  for (let y = 0; y < height; y += 64) {
    for (let x = 0; x < width; x += 64) split(x, y, 64);
  }
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="0 0 ${width} ${height}">${cells.join('')}</svg>\n`;
}

const tiles = codingTreeSvg(1600, 896);
writeFileSync('site/header-tiles.svg', tiles);
const tilesUrl = `data:image/svg+xml;base64,${Buffer.from(tiles).toString('base64')}`;

const card = ({ width, height, footer }) => `<!DOCTYPE html>
<link href="https://fonts.googleapis.com/css2?family=Bricolage+Grotesque:opsz,wght@12..96,600;12..96,800&display=block" rel="stylesheet">
<style>
  body { margin: 0; width: ${width}px; height: ${height}px; box-sizing: border-box;
    padding: 0 80px; display: flex; flex-direction: column; justify-content: center;
    color: #fff; font-family: 'Bricolage Grotesque', sans-serif;
    background: url(${tilesUrl}) right center,
      linear-gradient(102deg, #3a12c4 0%, #7a12c0 34%, #d8127d 66%, #ff7a18 100%); }
  h1 { margin: 0; font-size: 172px; line-height: 1; font-weight: 800; letter-spacing: -0.035em; }
  p { margin: 20px 0 0; font-size: 46px; line-height: 1.2; font-weight: 600; max-width: 850px; }
  p + p { margin-top: 28px; font-size: 27px; }
</style>
<h1>hevc.js</h1>
<p>Play HEVC/H.265 in browsers without native support</p>
<p>${footer}</p>`;

const browser = await chromium.launch();
const page = await browser.newPage();
for (const { path, width, height, footer } of [
  { path: 'docs/assets/header.png', width: 1280, height: 520,
    footer: 'Plugins for dash.js, Shaka Player and hls.js. No server changes.' },
  { path: 'site/og-image.png', width: 1200, height: 630,
    footer: 'Open source, MIT license. hevcjs.dev' },
]) {
  await page.setViewportSize({ width, height });
  await page.setContent(card({ width, height, footer }), { waitUntil: 'networkidle' });
  await page.evaluate(() => document.fonts.ready);
  await page.screenshot({ path });
}
await browser.close();
