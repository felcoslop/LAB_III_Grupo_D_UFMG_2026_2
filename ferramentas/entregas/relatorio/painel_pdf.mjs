// Exporta o painel (modo demo, geometria do robô final com 7 sensores) em página inteira, na largura de computador:
// PDF vetorial (as telas WebGL viram imagem) e PNG de conferência. Gera a figura painel_completo.pdf do relatório final.
// Uso, da raiz: NODE_PATH=$(npm root -g) node ferramentas/entregas/relatorio/painel_pdf.mjs "$PWD/painel/painel_sumo.html" "$PWD/doc/entregas/07_relatorio_final/painel_completo" 1440
import { createRequire } from "node:module";
const requer = createRequire(import.meta.url);
const pw = requer("playwright");
const [,, html, saida, largura = "1440"] = process.argv;
const W = Number(largura);
const nav = await pw.chromium.launch({ args: ["--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--no-sandbox"] });
const pg = await nav.newPage({ viewport: { width: W, height: 900 }, deviceScaleFactor: 2 });
const erros = [];
pg.on("pageerror", (e) => erros.push(String(e)));
await pg.goto("file://" + html);
// geometria do robô final (LAB3-B, 7 sensores), a mesma que o firmware manda no cabeçalho
await pg.evaluate(() => {
  const g = [["FE",83,33,20,20.7,0],["FC",90,0,0,20.7,0],["FD",83,-33,-20,20.7,0],["LE",54,72,90,20.7,0],["LD",54,-72,-90,20.7,0],["TE",-27,12,160,25,1],["TD",-27,-12,-160,25,1]];
  g.forEach(([n,x,y,a,z,pe], i) => linha(`G,${i},${n},${x},${y},${a},${z},${pe},7`));
  linha("B,118,31,74.5,74.5,56.5,20.7,ROBO,126.8,32,20");
  S.v = S.geo.map(() => -1); S.r = S.geo.map(() => -1);
});
await pg.click("#bDemo");
await pg.waitForTimeout(6000);
await pg.emulateMedia({ media: "screen" });
const H = await pg.evaluate(() => Math.ceil(Math.max(document.documentElement.scrollHeight, document.body.scrollHeight)));
await pg.setViewportSize({ width: W, height: H });
await pg.waitForTimeout(1500);
await pg.screenshot({ path: saida + ".png", fullPage: true });
// a impressão em PDF não leva o conteúdo das telas WebGL: cada uma vira uma imagem do que está na tela
const gl = await pg.evaluate(() => { let n = 0; for (const c of document.querySelectorAll("canvas")) { if (c.getContext("2d") === null) { c.dataset.gl = String(n++); } } return n; });
for (let i = 0; i < gl; i++) {
  const loc = pg.locator(`canvas[data-gl="${i}"]`);
  const png = await loc.screenshot();
  await pg.evaluate(([i, b64]) => {
    const c = document.querySelector(`canvas[data-gl="${i}"]`);
    const img = document.createElement("img");
    img.src = "data:image/png;base64," + b64;
    const r = c.getBoundingClientRect();
    img.style.cssText = `width:${r.width}px;height:${r.height}px;display:block`;
    img.className = c.className;
    c.replaceWith(img);
  }, [i, png.toString("base64")]);
}
await pg.waitForTimeout(500);
console.log("telas WebGL trocadas por imagem:", gl);
await pg.pdf({ path: saida + ".pdf", width: W + "px", height: H + "px", printBackground: true, pageRanges: "1", margin: { top: "0", right: "0", bottom: "0", left: "0" } });
console.log("altura", H, "erros", erros.length, erros.slice(0, 3));
await nav.close();
