// smoke_estavel.mjs
// Teste no navegador (Chromium sem tela) de que o painel não pula com as medidas mudando: o robô de mentira manda medidas
// sorteadas a cada quadro (servidor.ruido), de 1 a 4 algarismos ou sem medida, e o teste anota, a cada 100 ms por 6 s, a
// posição e o tamanho de todo elemento com id. Nenhum pode mudar mais de 1 px, a não ser as barras dos sensores de linha,
// que são gráficos de propósito. Roda no celular em pé, no celular deitado e no computador. Na competição de 01/12, no
// celular, uma pílula do topo que crescia com o texto quebrava a linha e a página inteira subia e descia sem parar.
// Uso: node teste/painel/smoke_estavel.mjs   (precisa de "playwright" ou "playwright-core"; CHROME_PATH aponta o Chrome)
import path from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { iniciaRoboFalso } from "./robo_falso.mjs";

const aqui = path.dirname(fileURLToPath(import.meta.url));
const painelHtml = path.resolve(aqui, "..", "..", "painel", "painel_sumo.html");
const requer = createRequire(import.meta.url);
let pw;
try { pw = requer("playwright"); } catch { pw = requer("playwright-core"); }
const lancamento = { headless: true, args: ["--no-sandbox"] };
if (process.env.CHROME_PATH) lancamento.executablePath = process.env.CHROME_PATH;
let falhas = 0;
const confere = (ok, oque, extra = "") => { console.log(`${ok ? "ok   " : "FALHA"}  ${oque}${extra !== "" ? "  " + extra : ""}`); if (!ok) falhas++; };

const robo = await iniciaRoboFalso();
robo.ruido = true;
const navegador = await pw.chromium.launch(lancamento);
for (const [nome, vp, movel] of [["celular em pé", { width: 390, height: 844 }, true], ["celular deitado", { width: 844, height: 390 }, true],
                                 ["computador", { width: 1366, height: 768 }, false]]) {
  const ctx = await navegador.newContext({ viewport: vp, isMobile: movel, hasTouch: movel, deviceScaleFactor: movel ? 2 : 1 });
  const p = await ctx.newPage();
  await p.goto("file://" + painelHtml);
  await p.selectOption("#selCon", "wifi"); await p.fill("#ip", "127.0.0.1:" + robo.porta()); await p.click("#bConn");
  await p.waitForFunction(() => conectado && S.luta, null, { timeout: 8000 });
  await p.waitForTimeout(1000);
  const r = await p.evaluate(async () => {
    const els = [...document.querySelectorAll("[id]")].filter((e) => e.getClientRects().length && !/^bbar/.test(e.id) && !["CANVAS", "svg"].includes(e.tagName));
    const hist = new Map();
    for (let k = 0; k < 60; k++) {
      for (const e of els) { const b = e.getBoundingClientRect(); const a = hist.get(e) || []; a.push([b.left, b.top + scrollY, b.width, b.height]); hist.set(e, a); }
      await new Promise((ok) => setTimeout(ok, 100));
    }
    const mexeu = [];
    for (const [e, a] of hist) {
      const d = [0, 1, 2, 3].map((i) => Math.max(...a.map((x) => x[i])) - Math.min(...a.map((x) => x[i])));
      if (d.some((x) => x > 1)) mexeu.push(`${e.id} x${d[0].toFixed(0)} y${d[1].toFixed(0)} w${d[2].toFixed(0)} h${d[3].toFixed(0)}`);
    }
    return { n: els.length, mexeu, rola: document.documentElement.scrollWidth > innerWidth };
  });
  confere(r.mexeu.length === 0, `${nome}: ${r.n} elementos parados por 6 s com as medidas mudando`, r.mexeu.slice(0, 6).join("; "));
  confere(!r.rola, `${nome}: sem rolagem para o lado`);
  await ctx.close();
}
await navegador.close();
robo.fecha();
console.log(falhas ? `\nERRO: ${falhas} falha(s)` : "\nOK: 0 falha(s)");
process.exit(falhas ? 1 : 0);
