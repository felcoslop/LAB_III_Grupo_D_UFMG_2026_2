// Gera uma folha por peça: vista frontal, lateral esquerda, superior (1º diedro) e isométrica, com as cotas gerais em cm.
import {createRequire} from 'module'; import path from 'path'; import fs from 'fs';
const require = createRequire(import.meta.url);
const {chromium} = require('playwright');
const pasta = process.cwd();
const pecas = JSON.parse(fs.readFileSync('pecas.json', 'utf8'));
const cm = v => (v / 10).toFixed(2).replace('.', ',');
const b = await chromium.launch({args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader']});
const p = await b.newPage({viewport: {width: 1600, height: 1100}, deviceScaleFactor: 1});
p.on('pageerror', e => console.log('erro:', e.message));
await p.route('http://cad.local/**', r => r.fulfill({path: path.join(pasta, new URL(r.request().url()).pathname)}));
await p.goto('http://cad.local/pagina.html'); await p.waitForFunction('window.pronto');
for (const pc of pecas) {
  const [mn, mx] = await p.evaluate(async f => { limpa(); return await carrega(f, {cor: 0xc9ccd2, ang: 25}); }, pc.arquivo);
  const c = mn.map((v, i) => (v + mx[i]) / 2); const d = mx.map((v, i) => v - mn[i]);
  const ajusta = (hh, hv) => Math.max(hv * 0.62, hh * 0.62 / (1600 / 1100));
  const vistas = [
    // frontal: olhando da frente do robô (frente do CAD em -x); horizontal = y, vertical = z
    {nome: 'frontal', dir: [-1, 0, 0], up: [0, 0, 1], z: ajusta(d[1], d[2]), cotas: [
      [[mn[0], mx[1], mn[2]], [mn[0], mn[1], mn[2]], [0, 0, -0.16], cm(d[1])],
      [[mn[0], mn[1], mn[2]], [mn[0], mn[1], mx[2]], [0, -0.16, 0], cm(d[2])]]},
    // lateral esquerda (lado -y do CAD); horizontal = x, vertical = z
    {nome: 'lateral', dir: [0, -1, 0], up: [0, 0, 1], z: ajusta(d[0], d[2]), cotas: [
      [[mn[0], mn[1], mn[2]], [mx[0], mn[1], mn[2]], [0, 0, -0.16], cm(d[0])],
      [[mx[0], mn[1], mn[2]], [mx[0], mn[1], mx[2]], [0.16, 0, 0], cm(d[2])]]},
    // superior: frente para cima
    {nome: 'superior', dir: [0, 0, 1], up: [-1, 0, 0], z: ajusta(d[1], d[0]), cotas: [
      [[mx[0], mx[1], mx[2]], [mx[0], mn[1], mx[2]], [0.16, 0, 0], cm(d[1])],
      [[mn[0], mx[1], mx[2]], [mx[0], mx[1], mx[2]], [0, 0.16, 0], cm(d[0])]]},
    {nome: 'iso', dir: [-1, -1.15, 0.85], up: [0, 0, 1], z: Math.max(...d) * 0.62, cotas: []},
  ];
  for (const v of vistas) {
    await p.evaluate(([v, c]) => vista(v.dir, v.up, v.z, c), [v, c]);
    // o deslocamento da linha de cota é uma fração do tamanho da vista
    await p.evaluate(([cs, z]) => { for (const [a, bb, off, t] of cs) cota(a, bb, off.map(o => o * z * 1.0), t, {fs: 36}); }, [v.cotas, v.z]);
    await p.locator('#wrap').screenshot({path: `folhas/${pc.nome}_${v.nome}.png`});
  }
  console.log('ok', pc.nome, d.map(x => x.toFixed(1)).join(' x '));
}
await b.close();
