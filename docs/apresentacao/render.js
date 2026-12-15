const { chromium } = require('playwright');
const fs = require('fs');
(async () => {
  const [,, html, pdf, png, video, label] = process.argv;
  let src = fs.readFileSync(html, 'utf8');
  const link = video ? `<a href="${video}">${label || video}</a>` : 'Cole aqui o link do YouTube';
  src = src.replace('__VIDEO__', link);
  const tmp = html.replace('.html', '.render.html');
  fs.writeFileSync(tmp, src);
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1920, height: 1080 } });
  await p.goto('file://' + tmp);
  await p.evaluate(() => document.fonts.ready);
  await p.pdf({ path: pdf, width: '1920px', height: '1080px', printBackground: true, pageRanges: '' });
  if (png) {
    const n = await p.locator('.slide').count();
    for (let i = 0; i < n; i++) await p.locator('.slide').nth(i).screenshot({ path: `${png}-${i + 1}.png` });
  }
  await b.close();
})();
