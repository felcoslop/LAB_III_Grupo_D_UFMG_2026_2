// uso: node render.mjs cena.json saida.svg saida.pdf
// Duas passadas: a primeira exporta para pegar a fonte Excalifont embutida; a segunda mede os textos com ela.
import {createRequire} from 'module'; import fs from 'fs';
const require = createRequire(import.meta.url);
const {chromium} = require('playwright');
const [,, cena, outSvg, outPdf] = process.argv;
const skel = JSON.parse(fs.readFileSync(cena, 'utf8'));
const b = await chromium.launch(); const p = await b.newPage();
await p.goto('http://localhost:8765/index.html'); await p.waitForFunction(() => window.pronto);
let svg = await p.evaluate(async s => await window.renderScene(s), skel);
const css = (svg.match(/<style class="style-fonts">([\s\S]*?)<\/style>/) || [])[1] || '';
await p.evaluate(async c => { const st = document.createElement('style'); st.textContent = c; document.head.appendChild(st);
  await document.fonts.load('20px Excalifont', 'Ááãçõ→↔ ABC abc 123'); await document.fonts.ready; }, css);
svg = await p.evaluate(async s => await window.renderScene(s), skel);
fs.writeFileSync(outSvg, svg);
const m = svg.match(/viewBox="0 0 ([\d.]+) ([\d.]+)"/); const w = Math.ceil(+m[1]), h = Math.ceil(+m[2]);
const p2 = await b.newPage();
await p2.setContent(`<html><body style="margin:0">${svg}</body></html>`, {waitUntil: 'networkidle'});
await p2.pdf({path: outPdf, width: w + 'px', height: (h + 2) + 'px', printBackground: true, pageRanges: '1'});
await b.close(); console.log('ok', w, h);
