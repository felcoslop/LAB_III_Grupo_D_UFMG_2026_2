// smoke_controle.mjs
// Teste no navegador (Chromium sem tela, com celular emulado) da página do controle remoto (painel/controle.html), servida
// pelo robô de mentira em /controle, como o firmware faz: joystick de direção, gatilhos de frente e ré com a rampa de
// velocidade e o toque rápido, curva com os dois juntos, PARAR, manobra de borda, largada
// segurada, modo de batalha, avisos de sinal fraco e de robô sem resposta, a página travada com o robô em luta, nada fora
// da tela no celular deitado e em pé e nada pulando na tela com as medidas mudando.
// Uso: node teste/painel/smoke_controle.mjs   (precisa de "playwright" ou "playwright-core"; CHROME_PATH aponta o Chrome)
// Com FOTOS=pasta, salva uma foto da página em cada tamanho de tela.
import { createRequire } from "node:module";
import path from "node:path";
import { iniciaRoboFalso } from "./robo_falso.mjs";

const requer = createRequire(import.meta.url);
let pw;
try { pw = requer("playwright"); } catch { pw = requer("playwright-core"); }
const lancamento = { headless: true, args: ["--no-sandbox"] };
if (process.env.CHROME_PATH) lancamento.executablePath = process.env.CHROME_PATH;

let falhas = 0;
const confere = (ok, oque, extra = "") => { console.log(`${ok ? "ok   " : "FALHA"}  ${oque}${extra !== "" ? "  " + extra : ""}`); if (!ok) falhas++; };
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
async function ate(cond, ms = 5000) { const t = Date.now(); while (Date.now() - t < ms) { if (await cond()) return true; await espera(40); } return false; }

const robo = await iniciaRoboFalso();
const url = `http://127.0.0.1:${robo.porta()}/controle`;
const navegador = await pw.chromium.launch(lancamento);
const erros = [];
async function abre(viewport, extra = {}) {
  const ctx = await navegador.newContext({ viewport, hasTouch: true, isMobile: true, deviceScaleFactor: 2, ...extra });
  const p = await ctx.newPage();
  p.on("pageerror", (e) => erros.push(String(e)));
  p.on("console", (m) => { if (m.type() === "error" && !/Failed to load resource|net::ERR/.test(m.text())) erros.push(m.text()); });
  await p.goto(url);
  return { ctx, p };
}
const movs = () => robo.recebidos.filter((c) => /^mov /.test(c));
const ultimoMov = () => { const m = movs(); return m.length ? m[m.length - 1].split(" ").map(Number) : null; };

// ---------- celular deitado (iPhone de 6,1 polegadas: 844 x 390) ----------
const { ctx, p } = await abre({ width: 844, height: 390 });
confere(await ate(async () => (await p.textContent("#estado")) === "Em espera"), "a página conecta e mostra o robô em espera", await p.textContent("#estado"));
confere(await ate(async () => /-58 dBm/.test(await p.textContent("#sinalTx"))), "o sinal do Wi-Fi aparece em dBm, com o atraso", await p.textContent("#sinalTx"));
confere(/Rush, oponente claro \(chave física\)/.test(await p.textContent("#escolha")), "a escolha em uso e de onde ela vem", await p.textContent("#escolha"));
confere(robo.controles() === 1, "a página abre o fluxo leve do controle (/stream?c=1)", robo.controles());

// joystick de direção: para o lado gira no lugar, sem andar; para cima ou para baixo não faz nada; soltar para
const jb = await p.locator("#joy").boundingBox();
const cx = jb.x + jb.width / 2, cy = jb.y + jb.height / 2;
robo.recebidos.length = 0;
await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx + jb.width * 0.4, cy, { steps: 4 });
await espera(150);
const n0 = movs().length;
await espera(1000);
const direita = ultimoMov();
confere(direita && direita[1] === 0 && direita[2] < -100 && direita[3] === 300, "joystick para a direita: gira para a direita no lugar, avanço zero, pacotes de 0,3 s", direita && direita.join(" "));
const n1s = movs().length - n0;
confere(n1s >= 7 && n1s <= 13, "segurando 1 s: um pacote a cada 100 ms (o robô para sozinho sem pacote novo)", n1s);
await p.mouse.move(cx - jb.width * 0.4, cy, { steps: 4 }); await espera(300);
const esquerda = ultimoMov();
confere(esquerda && esquerda[1] === 0 && esquerda[2] > 100, "joystick para a esquerda: gira para a esquerda no lugar", esquerda && esquerda.join(" "));
await p.mouse.move(cx - jb.width * 0.06, cy - jb.height * 0.4, { steps: 4 }); await espera(300);
const cima = ultimoMov();
confere(cima && cima[1] === 0 && Math.abs(cima[2]) < 15, "joystick para cima: não anda (só a posição de lado conta)", cima && cima.join(" "));
await p.mouse.up(); await espera(300);
const solto = ultimoMov();
confere(solto && solto[1] === 0 && solto[2] === 0, "soltar o joystick: mov 0 0 (parada)", solto && solto.join(" "));
confere(robo.recebidos.every((c) => !/^mov .* [013]$/.test(c) || / 3$/.test(c)), "o controle ignora a linha branca de fábrica (flag 3)");

// gatilho de frente segurado: começa devagar (70 mm/s) e sobe aos poucos até o máximo (480 mm/s) em 1,5 s; soltar para
const gf = await p.locator("#gFrente").boundingBox(), gr = await p.locator("#gRe").boundingBox();
robo.recebidos.length = 0;
await p.mouse.move(gf.x + gf.width / 2, gf.y + gf.height / 2); await p.mouse.down();
await espera(250);
const comeco = movs().map((c) => +c.split(" ")[1]);
await espera(600);
const meio = ultimoMov();
await espera(1100);
const topo = ultimoMov();
confere(comeco.length && comeco[0] >= 60 && comeco[0] <= 100, "gatilho de frente: começa devagar", comeco.join(" "));
confere(meio && meio[1] > comeco[0] + 40 && meio[1] < 400 && meio[2] === 0, "segurando 0,85 s: mais rápido, ainda abaixo do máximo, reto", meio && meio.join(" "));
confere(topo && topo[1] === 480 && topo[2] === 0, "segurando 1,9 s: no máximo, 480 mm/s", topo && topo.join(" "));
const vs = movs().map((c) => +c.split(" ")[1]);
confere(vs.every((v, i) => i === 0 || v >= vs[i - 1]), "a velocidade só sobe enquanto o gatilho está segurado", vs.join(" "));
const pacotes = movs().length;
confere(pacotes >= 14 && pacotes <= 24, "a rampa vai nos pacotes de 100 ms, sem encher o rádio", pacotes);
await p.mouse.up(); await espera(300);
const soltoG = ultimoMov();
confere(soltoG && soltoG[1] === 0 && soltoG[2] === 0, "soltar o gatilho: mov 0 0 (parada)", soltoG && soltoG.join(" "));

// gatilho de ré segurado: anda para trás
robo.recebidos.length = 0;
await p.mouse.move(gr.x + gr.width / 2, gr.y + gr.height / 2); await p.mouse.down(); await espera(500);
const re = ultimoMov();
confere(re && re[1] < -60 && re[2] === 0, "gatilho de ré: anda para trás", re && re.join(" "));
await p.mouse.up(); await espera(250);

// toque rápido no gatilho: um pulso devagar de 200 ms, sem a parada logo em seguida
robo.recebidos.length = 0;
await p.tap("#gFrente"); await espera(400);
const pulso = movs().find((c) => / 200 3$/.test(c));
confere(!!pulso && +pulso.split(" ")[1] === 70 && +pulso.split(" ")[2] === 0, "toque rápido no gatilho de frente: pulso de 70 mm/s por 200 ms", movs().join(" | "));
confere(movs().indexOf(pulso) === movs().length - 1, "e nada de parada logo depois do pulso", movs().join(" | "));

// gatilho e joystick juntos (dois dedos): curva; os dois gatilhos juntos: freio
const cdp = await ctx.newCDPSession(p);
const ponto = (x, y, id) => ({ x, y, id });
const pj = ponto(cx, cy, 1), pf = ponto(gf.x + gf.width / 2, gf.y + gf.height / 2, 2), pr = ponto(gr.x + gr.width / 2, gr.y + gr.height / 2, 3);
robo.recebidos.length = 0;
await cdp.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [pj, pf] });
for (let i = 1; i <= 4; i++) await cdp.send("Input.dispatchTouchEvent", { type: "touchMove", touchPoints: [ponto(cx - jb.width * 0.1 * i, cy, 1), pf] });
await espera(500);
const curvaE = ultimoMov();
confere(curvaE && curvaE[1] > 60 && curvaE[2] > 50, "frente com o joystick para a esquerda: curva para a esquerda", curvaE && curvaE.join(" "));
await cdp.send("Input.dispatchTouchEvent", { type: "touchMove", touchPoints: [ponto(cx - jb.width * 0.4, cy, 1), pf, pr] });
await espera(400);
const freio = ultimoMov();
confere(freio && freio[1] === 0 && freio[2] > 50, "os dois gatilhos juntos: avanço zero (freio), o giro continua", freio && freio.join(" "));
await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
await espera(300);
const soltoTudo = ultimoMov();
confere(soltoTudo && soltoTudo[1] === 0 && soltoTudo[2] === 0, "soltar os dedos: mov 0 0", soltoTudo && soltoTudo.join(" "));

// PARAR passa na frente
robo.recebidos.length = 0;
await p.tap("#btParar"); await espera(250);
confere(robo.recebidos.includes("stop"), "PARAR manda stop");

// manobra de borda para os dois lados
await p.tap("#btBordaE"); await p.tap("#btBordaD"); await espera(400);
confere(robo.recebidos.includes("manobra borda e") && robo.recebidos.includes("manobra borda d"), "manobra de borda para a esquerda e para a direita");

// largada: soltar antes de 1 s não larga; segurar 1 s larga
robo.recebidos.length = 0;
const lb = await p.locator("#btLargar").boundingBox();
await p.mouse.move(lb.x + lb.width / 2, lb.y + lb.height / 2); await p.mouse.down(); await espera(400); await p.mouse.up(); await espera(300);
confere(!robo.recebidos.includes("go"), "largada segurada por 0,4 s: nada acontece");
await p.mouse.down(); await espera(1250); await p.mouse.up(); await espera(300);
confere(robo.recebidos.includes("go"), "largada segurada por 1 s: go");
confere(await ate(async () => (await p.textContent("#estado")) === "Contagem"), "o robô em contagem aparece no topo", await p.textContent("#estado"));
confere(await ate(async () => await p.locator("#fora").isVisible()), "com o robô fora da ESPERA, o joystick trava com o aviso");
robo.recebidos.length = 0;
await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx + 100, cy, { steps: 3 }); await espera(400); await p.mouse.up();
confere(movs().filter((c) => !/^mov 0 0 /.test(c)).length === 0, "em contagem ou luta o joystick nao manda movimento", movs().join(" | "));
confere(await p.locator("#btBordaE").isDisabled() && await p.locator("#btLargar").isDisabled() && await p.locator("#gFrente").isDisabled() &&
        await p.locator("#gRe").isDisabled() && !(await p.locator("#btParar").isDisabled()),
        "em luta, gatilhos, manobra e largada travados; PARAR sempre livre");
await p.tap("#btParar");
confere(await ate(async () => (await p.textContent("#estado")) === "Em espera" && !(await p.locator("#fora").isVisible())), "PARAR na luta: de volta à espera, controles livres");

// modo de batalha: escolha do controle, até mexer na chave
robo.recebidos.length = 0;
await p.tap("#btModo");
confere(await p.locator("#folhaModo").isVisible(), "o botão do modo abre a folha do modo de batalha");
await p.tap('#estrs button[data-e="1"]'); await espera(300);
confere(robo.recebidos.includes("ajuste dip 2"), "Flank: ajuste dip 2", robo.recebidos.join(" | "));
confere(await ate(async () => /Flank, oponente claro \(escolha do controle\)/.test(await p.textContent("#escolha"))), "o topo mostra Flank, escolha do controle", await p.textContent("#escolha"));
await p.tap("#mRast"); await espera(300);
confere(robo.recebidos.includes("ajuste dip 10"), "Rastreio liga a via 4: ajuste dip 10", robo.recebidos.join(" | "));
await p.tap("#mChave"); await espera(300);
confere(robo.recebidos.includes("ajuste dip chave"), "Seguir a chave física: ajuste dip chave");
confere(await ate(async () => /\(chave física\)/.test(await p.textContent("#escolha"))), "o topo volta para a chave física");
await p.tap("#fechaModo");

// sinal fraco e robô sem resposta
robo.rssi = -83;
confere(await ate(async () => /Sinal fraco/.test(await p.textContent("#aviso"))), "sinal abaixo de -78 dBm: aviso para chegar mais perto", await p.textContent("#aviso"));
robo.rssi = -58;
confere(await ate(async () => (await p.getAttribute("#aviso", "data-v")) === null), "sinal bom de novo: o aviso some");
robo.mudo = true;
confere(await ate(async () => /Sem resposta do robô/.test(await p.textContent("#aviso")), 4000), "robô sem responder por 1,5 s: aviso de sem resposta", await p.textContent("#aviso"));
robo.solta();
confere(await ate(async () => (await p.getAttribute("#aviso", "data-v")) === null, 5000), "o robô volta a responder: o aviso some");

// robô que reinicia no meio do controle (queda de tensão, 13/12): o fluxo cai e nada responde por 2 s; a página volta
// sozinha, sem recarregar, mostra por que a rede caiu e os gatilhos voltam a andar
{
  const aberturas0 = robo.aberturasControle;
  robo.mudo = true; robo.congelaU = true; robo.derrubaFluxos();
  confere(await ate(async () => /Reconectando; a página volta sozinha/.test(await p.textContent("#aviso")), 4000),
          "robô fora do ar: o aviso diz que a página reconecta sozinha", await p.textContent("#aviso"));
  await espera(800);
  robo.congelaU = false; robo.solta();
  confere(await ate(async () => robo.aberturasControle > aberturas0 && robo.controles() > 0, 6000), "o fluxo do controle foi reaberto sozinho", robo.aberturasControle - aberturas0);
  confere(await ate(async () => (await p.textContent("#estado")) === "Em espera" && (await p.getAttribute("#aviso", "data-v")) === null, 6000),
          "robô de volta: a página volta sozinha para Em espera, sem recarregar e sem aviso", await p.textContent("#estado"));
  robo.manda("! o robo reiniciou ha 1 s por QUEDA DE TENSAO (brownout): bateria da logica fraca ou pico de corrente dos motores");
  confere(await ate(async () => /o robo reiniciou ha 1 s/.test(await p.textContent("#recado"))), "o motivo da queda aparece na tela", await p.textContent("#recado"));
  await espera(5000);
  confere(/o robo reiniciou/.test(await p.textContent("#recado")) && (await p.getAttribute("#recado", "data-v")) !== null, "o motivo fica na tela mais que um recado comum (15 s)");
  robo.recebidos.length = 0;
  const gfb = await p.locator("#gFrente").boundingBox();
  await p.mouse.move(gfb.x + gfb.width / 2, gfb.y + gfb.height / 2); await p.mouse.down(); await espera(400); await p.mouse.up(); await espera(250);
  confere(movs().some((c) => +c.split(" ")[1] > 0), "depois da volta, o gatilho de frente anda de novo", movs().join(" | "));
}

// radar ao vivo: a medida de cada ToF vira um eco na direção dele, 10 leituras por segundo
robo.u.sens = [[90, -1], [20, 400], [0, 300], [-20, -1], [-90, 150], [160, -1], [-160, -3]];
Object.assign(robo.u, { visto: 1, ang: 5, dist: 300 });
confere(await ate(async () => /ao vivo, \d+ leituras\/s/.test(await p.textContent("#vivoTx"))), "radar: ao vivo, com as leituras por segundo", await p.textContent("#vivoTx"));
await espera(1200);
const taxa = +(/(\d+) leituras/.exec(await p.textContent("#vivoTx")) || [0, 0])[1];
confere(taxa >= 7 && taxa <= 12, "radar: perto de 10 leituras por segundo", taxa);
const ecos = await p.evaluate(() => [...document.querySelectorAll("#ecos circle")].map((c) => ({ o: +c.style.opacity, t: c.style.transform })));
const visiveis = ecos.filter((e) => e.o > 0.5).length;
confere(ecos.length === 7 && visiveis === 3, "radar: um eco por ToF, aceso só nos que medem algo (3 de 7)", `${visiveis} de ${ecos.length}`);
const fc = /translate\((-?[\d.]+)px, ?(-?[\d.]+)px\)/.exec(ecos[2].t), ld = /translate\((-?[\d.]+)px, ?(-?[\d.]+)px\)/.exec(ecos[4].t);
confere(fc && Math.abs(+fc[1]) < 1 && +fc[2] < -50 && ld && +ld[1] > 30 && Math.abs(+ld[2]) < 1, "radar: o eco do FC na frente e o do LD à direita", `${ecos[2].t} | ${ecos[4].t}`);
confere(await p.evaluate(() => document.querySelectorAll("#raios line")[6].getAttribute("stroke-dasharray") === "3 3"), "radar: sensor sem resposta com o raio tracejado");
// conexão presa: o fluxo aberto sem nada chegando. O radar escurece e diz há quanto tempo; o vigia abre o fluxo de novo
const ab0 = robo.aberturasControle;
robo.congelaU = true;
confere(await ate(async () => /sem leitura há/.test(await p.textContent("#vivoTx")) && (await p.getAttribute("#radarBox", "data-parado")) !== null, 2000),
        "fluxo parado: o radar escurece e diz há quanto tempo está sem leitura", await p.textContent("#vivoTx"));
confere(await ate(async () => robo.aberturasControle > ab0, 4500), "fluxo parado por 2,5 s: a página abre o fluxo de novo sozinha", robo.aberturasControle - ab0);
robo.congelaU = false;
confere(await ate(async () => /ao vivo/.test(await p.textContent("#vivoTx")) && (await p.getAttribute("#radarBox", "data-parado")) === null), "fluxo de volta: radar ao vivo de novo");
robo.u.sens = robo.u.sens.map(([a]) => [a, -1]);
Object.assign(robo.u, { visto: 0, dist: -1 });

// alcance maior do Wi-Fi: o botão pede, o estado vem do robô; sem o controle por 8 s, o robô volta ao normal sozinho
robo.recebidos.length = 0;
await p.tap("#btAlcance");
confere(await ate(async () => robo.recebidos.includes("wifi alcance 1") && (await p.getAttribute("#btAlcance", "aria-pressed")) === "true"),
        "botão de alcance: wifi alcance 1, e o botão aceso pelo estado do robô", robo.recebidos.join(" | "));
await p.tap("#btAlcance");
confere(await ate(async () => robo.recebidos.includes("wifi alcance 0") && (await p.getAttribute("#btAlcance", "aria-pressed")) === "false"),
        "segundo toque: wifi alcance 0, botão apagado", robo.recebidos.join(" | "));

// nada pulando na tela com as medidas mudando (oponente e linha)
await p.evaluate(() => { window.__cls = 0; new PerformanceObserver((l) => { for (const e of l.getEntries()) if (!e.hadRecentInput) window.__cls += e.value; }).observe({ type: "layout-shift", buffered: false }); });
for (let i = 0; i < 25; i++) {
  Object.assign(robo.u, { visto: i % 3 ? 1 : 0, ang: (i * 37) % 120 - 60, dist: 50 + (i * 113) % 750, borda: i % 4 === 0 ? 5 : 0 });
  robo.u.sens = robo.u.sens.map(([a], k) => [a, (i + k) % 3 ? 40 + ((i * 97 + k * 131) % 760) : -1]);
  robo.rssi = -50 - (i * 7) % 30;
  await espera(120);
}
const cls = await p.evaluate(() => window.__cls);
confere(cls < 0.01, "medidas mudando por 3 s: nada pula na tela (layout shift acumulado)", cls.toFixed(4));
Object.assign(robo.u, { visto: 0, borda: 0 }); robo.rssi = -58;
await ctx.close();

// ---------- tamanhos de tela: nada fora da tela nem cortado ----------
const telas = [["iphone_deitado", { width: 844, height: 390 }], ["iphone_pequeno_deitado", { width: 667, height: 375 }],
               ["android_deitado", { width: 915, height: 412 }], ["iphone_em_pe", { width: 390, height: 844 }],
               ["android_em_pe", { width: 412, height: 915 }], ["computador", { width: 1280, height: 800 }]];
for (const [nome, vp] of telas) {
  const t = await abre(vp, nome === "computador" ? { isMobile: false, hasTouch: false, deviceScaleFactor: 1 } : {});
  await ate(async () => (await t.p.textContent("#estado")) === "Em espera");
  const r = await t.p.evaluate(() => {
    const W = innerWidth, H = innerHeight, fora = [];
    for (const id of ["joy", "btParar", "btBordaE", "btBordaD", "btModo", "btLargar", "radar", "estado", "sinal", "btAlcance", "btTela", "btAjustes", "gFrente", "gRe", "lv", "lw", "vivoTx"]) {
      const b = document.getElementById(id).getBoundingClientRect();
      const minimo = /^g[FR]/.test(id) ? 60 : /^bt/.test(id) ? 44 : id === "joy" || id === "radar" ? 100 : 10;
      if (b.width < minimo || b.height < Math.min(minimo, 28) || b.left < 0 || b.top < 0 || b.right > W + 0.5 || b.bottom > H + 0.5) fora.push(`${id} ${Math.round(b.left)},${Math.round(b.top)} ${Math.round(b.width)}x${Math.round(b.height)}`);
    }
    // nada se sobrepõe: os botões, o joystick e o radar não podem se cruzar
    const ids = ["joy", "radar", "btParar", "btBordaE", "btBordaD", "btModo", "btLargar", "gFrente", "gRe", "lv"];
    for (let i = 0; i < ids.length; i++) for (let j = i + 1; j < ids.length; j++) {
      const a = document.getElementById(ids[i]).getBoundingClientRect(), b = document.getElementById(ids[j]).getBoundingClientRect();
      if (a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1) fora.push(`${ids[i]} cruza ${ids[j]}`);
    }
    const alvos = ["btParar", "btBordaE", "btBordaD", "btModo", "btLargar", "gFrente", "gRe"].map((id) => document.getElementById(id).getBoundingClientRect());
    const pequenos = alvos.filter((b) => b.height < 44).length;
    return { fora, rolagem: document.documentElement.scrollWidth > W || document.documentElement.scrollHeight > H, pequenos };
  });
  confere(r.fora.length === 0 && !r.rolagem && r.pequenos === 0, `${nome} (${vp.width}x${vp.height}): tudo na tela, sem rolagem, botões de pelo menos 44 px`,
          r.fora.join("; ") + (r.rolagem ? " rolagem" : "") + (r.pequenos ? ` ${r.pequenos} pequenos` : ""));
  if (process.env.FOTOS) await t.p.screenshot({ path: path.join(process.env.FOTOS, `controle_${nome}.png`) });
  await t.ctx.close();
}

confere(erros.length === 0, "nenhum erro de JavaScript na página", erros.slice(0, 3).join(" | "));
await navegador.close();
robo.fecha();
console.log(falhas ? `\nERRO: ${falhas} falha(s)` : "\nOK: 0 falha(s)");
process.exit(falhas ? 1 : 0);
