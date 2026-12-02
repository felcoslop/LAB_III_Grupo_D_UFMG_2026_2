// smoke_controle.mjs
// Teste no navegador (Chromium sem tela, com celular emulado) da página do controle remoto (painel/controle.html), servida
// pelo robô de mentira em /controle, como o firmware faz: joystick, setas e pulsos, PARAR, manobra de borda, largada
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

// joystick: para cima anda para a frente, para a esquerda gira para a esquerda; soltar para
const jb = await p.locator("#joy").boundingBox();
const cx = jb.x + jb.width / 2, cy = jb.y + jb.height / 2;
robo.recebidos.length = 0;
await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx, cy - jb.height * 0.4, { steps: 4 });
await espera(150);
const n0 = movs().length;
await espera(1000);
const frente = ultimoMov();
confere(frente && frente[1] > 200 && Math.abs(frente[2]) < 20 && frente[3] === 300, "joystick para cima: mov para a frente, pacotes de 0,3 s", frente && frente.join(" "));
const n1s = movs().length - n0;
confere(n1s >= 7 && n1s <= 13, "segurando 1 s: um pacote a cada 100 ms (o robô para sozinho sem pacote novo)", n1s);
await p.mouse.move(cx - jb.width * 0.4, cy, { steps: 4 }); await espera(300);
const giro = ultimoMov();
confere(giro && Math.abs(giro[1]) < 20 && giro[2] > 100, "joystick para a esquerda: gira para a esquerda no lugar", giro && giro.join(" "));
await p.mouse.up(); await espera(300);
const solto = ultimoMov();
confere(solto && solto[1] === 0 && solto[2] === 0, "soltar o joystick: mov 0 0 (parada)", solto && solto.join(" "));
confere(robo.recebidos.every((c) => !/^mov .* [013]$/.test(c) || / 3$/.test(c)), "o controle ignora a linha branca de fábrica (flag 3)");

// PARAR passa na frente
robo.recebidos.length = 0;
await p.tap("#btParar"); await espera(250);
confere(robo.recebidos.includes("stop"), "PARAR manda stop");

// manobra de borda para os dois lados
await p.tap("#btBordaE"); await p.tap("#btBordaD"); await espera(400);
confere(robo.recebidos.includes("manobra borda e") && robo.recebidos.includes("manobra borda d"), "manobra de borda para a esquerda e para a direita");

// setas: toque rápido é um pulso; segurar anda e soltar para
await p.tap("#tSetas"); await espera(100);
robo.recebidos.length = 0;
await p.tap('#setas button[data-k="f"]'); await espera(400);
const pulso = movs().find((c) => / 250 3$/.test(c));
confere(!!pulso && +pulso.split(" ")[1] > 0, "seta para a frente com um toque: um pulso de 250 ms", movs().join(" | "));
await p.tap("#tJoy");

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
await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx, cy - 100, { steps: 3 }); await espera(400); await p.mouse.up();
confere(movs().filter((c) => !/^mov 0 0 /.test(c)).length === 0, "em contagem ou luta o joystick nao manda movimento", movs().join(" | "));
confere(await p.locator("#btBordaE").isDisabled() && await p.locator("#btLargar").isDisabled() && !(await p.locator("#btParar").isDisabled()),
        "em luta, manobra e largada travadas; PARAR sempre livre");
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

// radar ao vivo: a medida de cada ToF vira um eco na direção dele, 10 leituras por segundo
robo.u.sens = [[90, -1], [20, 400], [0, 300], [-20, -1], [-90, 150], [160, -1], [-160, -3]];
Object.assign(robo.u, { visto: 1, ang: 5, dist: 300 });
confere(await ate(async () => /ao vivo, \d+ leituras por segundo/.test(await p.textContent("#vivoTx"))), "radar: ao vivo, com as leituras por segundo", await p.textContent("#vivoTx"));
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
    for (const id of ["joy", "btParar", "btBordaE", "btBordaD", "btModo", "btLargar", "radar", "estado", "sinal", "btAlcance", "btTela", "btAjustes", "tJoy", "tSetas", "vMax", "vivoTx"]) {
      const b = document.getElementById(id).getBoundingClientRect();
      const minimo = /^(bt|t[JS])/.test(id) ? 44 : id === "joy" || id === "radar" ? 100 : 10;
      if (b.width < minimo || b.height < Math.min(minimo, 28) || b.left < 0 || b.top < 0 || b.right > W + 0.5 || b.bottom > H + 0.5) fora.push(`${id} ${Math.round(b.left)},${Math.round(b.top)} ${Math.round(b.width)}x${Math.round(b.height)}`);
    }
    // nada se sobrepõe: os botões, o joystick e o radar não podem se cruzar
    const ids = ["joy", "radar", "btParar", "btBordaE", "btBordaD", "btModo", "btLargar"];
    for (let i = 0; i < ids.length; i++) for (let j = i + 1; j < ids.length; j++) {
      const a = document.getElementById(ids[i]).getBoundingClientRect(), b = document.getElementById(ids[j]).getBoundingClientRect();
      if (a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1) fora.push(`${ids[i]} cruza ${ids[j]}`);
    }
    const alvos = ["btParar", "btBordaE", "btBordaD", "btModo", "btLargar"].map((id) => document.getElementById(id).getBoundingClientRect());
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
