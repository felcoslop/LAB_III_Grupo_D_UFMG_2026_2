// uso: node fonte.mjs cena.json saida.excalidraw  (grava a cena completa, para abrir e editar no excalidraw.com)
import {createRequire} from 'module'; import fs from 'fs';
const require = createRequire(import.meta.url);
const {chromium} = require('playwright');
const [,, cena, out] = process.argv;
const skel = JSON.parse(fs.readFileSync(cena, 'utf8'));
const b = await chromium.launch(); const p = await b.newPage();
await p.goto('http://localhost:8765/index.html'); await p.waitForFunction(() => window.pronto);
const els = await p.evaluate(s => window.toFull(s), skel);
fs.writeFileSync(out, JSON.stringify({type: 'excalidraw', version: 2, source: 'https://excalidraw.com', elements: els,
  appState: {viewBackgroundColor: '#ffffff', gridSize: null}, files: {}}, null, 1));
await b.close(); console.log('ok', els.length);
