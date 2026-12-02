// Gera as imagens do CAD com cotas (chassi LAB3-B, 16/11/2026) em doc/img/cad_*.png.
// Uso: node gera_cotas.mjs PASTA_DOS_ARQUIVOS PASTA_DE_SAIDA [escala] [nomes...]
// A PASTA_DOS_ARQUIVOS tem a pagina.html, o three.module.js, o STLLoader.js e os STL (o roda.sh monta).
import {createRequire} from 'module';
import path from 'path';
const require = createRequire(import.meta.url);
const {chromium} = require('playwright');
const [,, pasta, saida, escalaTxt, ...so] = process.argv;
const escala = Number(escalaTxt || 1);

// referencial do robô (x para a frente, y para a esquerda, z do chão) -> referencial do CAD
const C = (xr, yr, zr) => [51 - xr, -yr, zr - 3];

const NOVO = {cor: 0xc9ccd2};
const MANTIDO = {cor: 0xe6d3ad, corAresta: 0x6b5a3a, opArestas: 0.45};
const COMPRADO = {cor: 0x4b5160, corAresta: 0x111111, opArestas: 0.35, ang: 40};
const CORES_LEG = [['#c9ccd2', 'chassi LAB3-B (STL de 16/11/2026)'],
  ['#e6d3ad', 'tampa em duas partes e hastes (02/12/2026); suportes dos motores (CAD de 20/10)'],
  ['#4b5160', 'motorredutores e rodas (referência)']];

const MANTIDAS = ['Topo', 'Topo_2', 'Haste_L', 'Haste_R', 'Suporte_L', 'Suporte_R'];
const RODAS = ['Roda_Motor_D', 'Roda_Motor_L'];

const SENS = {  // centro da janela de cada sensor no referencial do robô (x, y, altura da lente)
  FC: [90.3, 0, 20.7], FE: [82.8, 32.8, 20.7], FD: [82.8, -32.8, 20.7],
  LE: [54.4, 71.8, 20.7], LD: [54.4, -71.8, 20.7], TE: [-26.9, 12.5, 25.0], TD: [-27.0, -11.5, 25.0],
};

const imagens = {
  async chassi_iso(p) {
    await p.evaluate(async () => { limpa(); await carrega('modelo_limpo.stl', {cor: 0xc9ccd2}); });
    await p.evaluate(() => vista([-1, -1.15, 0.85], [0, 0, 1], 100, [8, 0, 18]));
    await p.evaluate(() => {
      titulo('Chassi LAB3-B: vista isométrica', 'STL final de 16/11/2026, cotas em mm');
      cota([-67, -74.5, 0], [82, -74.5, 0], [0, -26, 0], 'comprimento 149');
      cota([-67, 74.5, 0], [-67, -74.5, 0], [-26, 0, 0], 'largura 149');
      linha([1.13, -74.5, 53.52], [100, -74.5, 53.52], {cor: '#c2410c', lw: 1.1});
      linha([82, -74.5, 0], [100, -74.5, 0], {cor: '#c2410c', lw: 1.1});
      cota([96, -74.5, 0], [96, -74.5, 53.52], [0, 0, 0], 'altura 53,5', {horiz: true, lado: 1});
      cota([-23.3, -74.5, 43.9], [28.7, -74.5, 43.9], [0, 0, 22], 'lateral 52,2');
    });
  },
  async montado_iso(p) {
    await p.evaluate(async ([M, R]) => {
      limpa();
      await carrega('modelo_limpo.stl', {cor: 0xc9ccd2});
      for (const n of M) await carrega(n + '.stl', {cor: 0xe6d3ad, corAresta: 0x6b5a3a, opArestas: 0.45});
      for (const n of R) await carrega(n + '.stl', {cor: 0x4b5160, corAresta: 0x111111, opArestas: 0.35, ang: 40});
    }, [MANTIDAS, RODAS]);
    await p.evaluate(() => vista([-1, -1.15, 0.85], [0, 0, 1], 100, [8, 0, 18]));
    await p.evaluate((L) => {
      titulo('Robô montado: vista isométrica', 'chassi LAB3-B com a tampa superior de 02/12/2026, cotas em mm');
      cota([-67, -74.5, -3], [82, -74.5, -3], [0, -26, 0], 'comprimento 149');
      cota([-67, 74.5, -3], [-67, -74.5, -3], [-26, 0, 0], 'largura 149');
      linha([1.13, -74.5, 53.52], [100, -74.5, 53.52], {cor: '#c2410c', lw: 1.1});
      linha([82, -74.5, -3], [100, -74.5, -3], {cor: '#c2410c', lw: 1.1});
      cota([96, -74.5, -3], [96, -74.5, 53.52], [0, 0, 0], 'rampa a 56,5 do chão', {horiz: true, lado: 1});
      legenda(L, 40, 1000);
    }, CORES_LEG);
  },
  async topo(p) {
    await p.evaluate(async (R) => {
      limpa();
      await carrega('modelo_limpo.stl', {cor: 0xc9ccd2});
      for (const n of R) await carrega(n + '.stl', {cor: 0x4b5160, corAresta: 0x111111, opArestas: 0.35, ang: 40});
    }, RODAS);
    await p.evaluate(() => vista([0, 0, 1], [-1, 0, 0], 112, [14, 0, 0]));
    await p.evaluate(([S, eixo]) => {
      titulo('Chassi LAB3-B: vista de cima', 'frente para cima, cotas em mm a partir do eixo das rodas');
      const z = 60;
      linha([51, -100, z], [51, 98, z], {cor: '#1d4ed8', lw: 1.6, tr: [10, 6]});
      texto([51, 100, z], 'eixo das rodas (x = 0)', {cor: '#1d4ed8', fs: 20});
      cota([-67, -74.5, z], [51, -74.5, z], [0, -26, 0], '118');
      cota([51, -74.5, z], [82, -74.5, z], [0, -26, 0], '31');
      cota([-67, -74.5, z], [82, -74.5, z], [0, -52, 0], 'comprimento 149');
      cota([82, -74.5, z], [82, 74.5, z], [24, 0, 0], 'largura 149');
      cota([-23.5, 74.5, z], [28.7, 74.5, z], [0, 24, 0], 'lateral 52,2');
      for (const [n, [xr, yr, h]] of Object.entries(S)) ponto([51 - xr, -yr, z], {cor: '#1d4ed8', r: 6});
      const L = (n, dx, dy, al) => { const [xr, yr] = S[n]; const q = proj([51 - xr, -yr, z]);
        const f = v => v.toFixed(1).replace('.', ','); const t = n + ' (' + f(xr) + '; ' + f(yr) + ')';
        linha(q, [q[0] + dx * 0.85, q[1] + dy * 0.85], {px: true, cor: '#1d4ed8', lw: 1.2});
        texto([q[0] + dx, q[1] + dy], t, {px: true, cor: '#1d4ed8', fs: 20, al: al || 'center'}); };
      L('FC', 0, -150); L('FE', -40, -90, 'right'); L('FD', 40, -90, 'left');
      L('LE', 70, 45, 'left'); L('LD', -70, 45, 'right'); L('TE', -50, 55, 'right'); L('TD', 50, 55, 'left');
      texto([40, 1050], 'pontos: centro da janela de cada sensor, (x; y) em mm, x para a frente e y para a esquerda', {px: true, cor: '#4b5563', fs: 19, fundo: false});
    }, [SENS]);
  },
  async lateral(p) {
    await p.evaluate(async ([M, R]) => {
      limpa();
      await carrega('modelo_limpo.stl', {cor: 0xc9ccd2});
      for (const n of M) await carrega(n + '.stl', {cor: 0xe6d3ad, corAresta: 0x6b5a3a, opArestas: 0.45});
      for (const n of R) await carrega(n + '.stl', {cor: 0x4b5160, corAresta: 0x111111, opArestas: 0.35, ang: 40});
    }, [MANTIDAS, RODAS]);
    await p.evaluate(() => vista([0, -1, 0], [0, 0, 1], 72, [8, 0, 24]));
    await p.evaluate(([S, L]) => {
      titulo('Robô montado: vista lateral esquerda', 'frente à esquerda, cotas em mm a partir do chão e do eixo das rodas');
      const y = -80;
      linha([-90, y, -3], [100, y, -3], {cor: '#374151', lw: 1.6});
      texto([-88, y, -7], 'chão', {cor: '#374151', fs: 20, fundo: false});
      linha([51, y, -8], [51, y, 64], {cor: '#1d4ed8', lw: 1.6, tr: [10, 6]});
      ponto([51, y, 13], {cor: '#1d4ed8', r: 5});
      texto([51, y, 66], 'eixo das rodas', {cor: '#1d4ed8', fs: 20, al: 'center'});
      cota([-67, y, -3], [51, y, -3], [0, 0, -13], '118');
      cota([51, y, -3], [82, y, -3], [0, 0, -13], '31');
      cota([-67, y, -3], [82, y, -3], [0, 0, -25], '149');
      cota([1.13, y, -3], [1.13, y, 53.52], [-84, 0, 0], '56,5', {horiz: true});
      linha([1.13, y, 53.52], [-86, y, 53.52], {cor: '#c2410c', lw: 1.1});
      cota([-67, y, -3], [-67, y, 0], [-9, 0, 0], '');
      { const q = proj([-76, y, -1.5]); texto([q[0] - 12, q[1] - 22], 'vão livre 3', {px: true, cor: '#c2410c', fs: 20, al: 'right'}); }
      cota([51, y, -3], [51, y, 13], [-9, 0, 0], '16', {horiz: true});
      // lente dos sensores
      const le = [51 - S.LE[0], y, S.LE[2] - 3];
      ponto(le, {cor: '#1d4ed8', r: 6});
      cota([le[0], y, -3], le, [0, 0, 0], '20,7', {horiz: true, lado: 1});
      texto([le[0] + 4, y, le[2] + 7], 'lente do LE (FC, FE, FD, LE e LD)', {cor: '#1d4ed8', fs: 19});
      const te = [51 - S.TE[0], y, S.TE[2] - 3];
      ponto(te, {cor: '#1d4ed8', r: 6});
      cota([te[0], y, -3], te, [10, 0, 0], '25,0', {horiz: true, lado: 1});
      texto([te[0] + 4, y, te[2] + 30], 'lente do TE e do TD', {cor: '#1d4ed8', fs: 19, al: 'center'});
      linha([te[0], y, te[2]], [te[0] + 3, y, te[2] + 26], {cor: '#1d4ed8', lw: 1.2});
      arco([-67, y, 0], [-40, y, 0], [-49.4, y, 6], 120, '19°', {dr: 34});
      linha([-67, y, 0], [-35, y, 0], {cor: '#c2410c', lw: 1.1, tr: [6, 4]});
      arco([-31.0, y, 6], [-10, y, 6], [-5.3, y, 53.5], 70, '62°', {dr: 30});
      linha([-31.0, y, 6], [-8, y, 6], {cor: '#c2410c', lw: 1.1, tr: [6, 4]});
      legenda(L, 40, 1000);
    }, [SENS, CORES_LEG]);
  },
  async frente(p) {
    await p.evaluate(async ([M, R]) => {
      limpa();
      await carrega('modelo_limpo.stl', {cor: 0xc9ccd2});
      for (const n of M) await carrega(n + '.stl', {cor: 0xe6d3ad, corAresta: 0x6b5a3a, opArestas: 0.45});
      for (const n of R) await carrega(n + '.stl', {cor: 0x4b5160, corAresta: 0x111111, opArestas: 0.35, ang: 40});
    }, [MANTIDAS, RODAS]);
    await p.evaluate(() => vista([-1, 0, 0], [0, 0, 1], 80, [0, 0, 24]));
    await p.evaluate(([S, L]) => {
      titulo('Robô montado: vista de frente', 'cotas em mm a partir do chão e do plano de simetria');
      const x = -90;
      linha([x, -100, -3], [x, 100, -3], {cor: '#374151', lw: 1.6});
      linha([x, 0, -8], [x, 0, 64], {cor: '#1d4ed8', lw: 1.2, tr: [10, 6]});
      cota([x, 74.5, -3], [x, -74.5, -3], [0, 0, -16], 'largura 149');
      cota([x, -74.5, -3], [x, -74.5, 53.52], [0, -16, 0], '56,5', {horiz: true});
      for (const n of ['FC', 'FE', 'FD', 'LE', 'LD']) ponto([x, -S[n][1], S[n][2] - 3], {cor: '#1d4ed8', r: 6});
      cota([x, -32.8, 17.7], [x, 32.8, 17.7], [0, 0, -9], 'FE a FD 65,6');
      cota([x, -71.8, 17.7], [x, 71.8, 17.7], [0, 0, 27], 'LE a LD 143,6');
      for (const n of ['FC', 'FE', 'FD', 'LE', 'LD']) { const q = proj([x, -S[n][1], S[n][2] - 3]); texto([q[0], q[1] - 26], n, {px: true, cor: '#1d4ed8', fs: 19, al: 'center'}); }
      linha([x, 71.8, 17.7], [x, 96, 17.7], {cor: '#c2410c', lw: 1.1});
      cota([x, 92, -3], [x, 92, 17.7], [0, 0, 0], '20,7', {horiz: true, lado: 1});
      legenda(L, 40, 1000);
    }, [SENS, CORES_LEG]);
  },
};

const b = await chromium.launch({args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader']});
const p = await b.newPage({viewport: {width: 1600, height: 1100}, deviceScaleFactor: escala});
p.on('pageerror', e => console.log('erro:', e.message));
// a página e os módulos saem da pasta local, sem servidor
await p.route('http://cad.local/**', r => r.fulfill({path: path.join(pasta, new URL(r.request().url()).pathname)}));
await p.goto('http://cad.local/pagina.html');
await p.waitForFunction('window.pronto');
for (const [nome, f] of Object.entries(imagens)) {
  if (so.length && !so.includes(nome)) continue;
  await f(p);
  await p.locator('#wrap').screenshot({path: `${saida}/cad_${nome}.png`});
  console.log('ok', nome);
}
await b.close();
