// smoke_wifi.mjs
// Teste do painel no navegador (Chromium sem tela) contra o robô de mentira (robo_falso.mjs): o painel
// aberto do disco (file://) escolhe Wi-Fi, acha o robô, recebe o cabeçalho e os quadros, manda comandos
// em ordem, mostra a linha F do config.h e reconecta sozinho quando o fluxo cai.
// Uso: node teste/painel/smoke_wifi.mjs      (precisa do pacote "playwright" ou "playwright-core" do npm;
//      CHROME_PATH aponta o Chromium/Chrome quando ele não é o do Playwright)
import path from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { iniciaRoboFalso } from "./robo_falso.mjs";

const aqui = path.dirname(fileURLToPath(import.meta.url));
const painelHtml = path.resolve(aqui, "..", "..", "painel", "painel_sumo.html");
const requer = createRequire(import.meta.url);      // require respeita NODE_PATH, o import de módulo não
let pw;
try { pw = requer("playwright"); } catch { pw = requer("playwright-core"); }
const lancamento = { headless: true, args: ["--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--no-sandbox"] };
if (process.env.CHROME_PATH) lancamento.executablePath = process.env.CHROME_PATH;

let falhas = 0;
const confere = (ok, oque, extra = "") => { console.log(`${ok ? "ok   " : "FALHA"}  ${oque}${extra ? "  " + extra : ""}`); if (!ok) falhas++; };
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
async function ate(cond, ms = 5000) { const t = Date.now(); while (Date.now() - t < ms) { if (await cond()) return true; await espera(50); } return false; }

const robo = await iniciaRoboFalso();
const navegador = await pw.chromium.launch(lancamento);
const pagina = await navegador.newPage();
const erros = [];
pagina.on("pageerror", (e) => erros.push(String(e)));
// erros de rede esperados (porta recusada de propósito, fluxo derrubado) e avisos do WebGL por software não contam
pagina.on("console", (m) => { if (m.type() === "error" && !/WebGL|GPU|GL_|Failed to load resource|net::ERR/.test(m.text())) erros.push(m.text()); });
await pagina.goto("file://" + painelHtml);

// escolha de Wi-Fi mostra o campo do endereço
confere(!(await pagina.isVisible("#ip")), "campo do endereço escondido na USB");
await pagina.selectOption("#selCon", "wifi");
confere(await pagina.isVisible("#ip"), "campo do endereço aparece no Wi-Fi");

// endereço errado: não conecta e explica
await pagina.fill("#ip", "127.0.0.1:9");
await pagina.click("#bConn");
confere(await ate(async () => /não respondeu/.test(await pagina.textContent("#term")), 6000), "robô fora do ar: o painel explica o que conferir");
confere((await pagina.textContent("#status")) === "desconectado", "robô fora do ar: continua desconectado");

// endereço certo
await pagina.fill("#ip", "127.0.0.1:" + robo.porta());
await pagina.click("#bConn");
confere(await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado"), "conecta pelo Wi-Fi");
confere(await ate(() => robo.recebidos.includes("s1")), "pede o cabeçalho (s1) assim que o fluxo abre");
confere(await ate(() => pagina.evaluate(() => S.geo.length === 5 && S.bg.length === 4)), "recebe a geometria dos 5 ToF e dos 4 sensores de borda");
confere(await ate(() => pagina.evaluate(() => S.tgt && S.tgt.visto === true && S.tgt.ang === 15)), "os quadros D chegam e viram oponente a 15 graus");
confere(await ate(async () => /^Wi-Fi · \d+ Hz/.test(await pagina.textContent("#pRede"))), "o indicador de dados mostra Wi-Fi e a taxa");
// a taxa é calculada uma vez por segundo, e a primeira janela pega só parte de um segundo de quadros: espera uma janela inteira
await ate(() => pagina.evaluate(() => rede.hz > 20), 5000);
const hz = await pagina.evaluate(() => rede.hz);
confere(hz > 20, "taxa de quadros perto de 50 Hz", hz.toFixed(0) + " Hz");
confere(await pagina.evaluate(() => S.cfg && S.cfg.motores && S.cfg.wifi && !S.cfg.auto && S.cfg.tof === 5), "a linha F (config.h do firmware) é lida");
confere(await pagina.isDisabled("#selCon"), "a escolha USB ou Wi-Fi trava enquanto conectado");

// comandos chegam inteiros e na ordem
robo.recebidos.length = 0;
await pagina.evaluate(async () => { await enviar("mov 100 0 250 1"); await enviar("stop"); await enviar("lista"); });
confere(await ate(() => robo.recebidos.length >= 3), "três comandos chegam ao robô");
confere(JSON.stringify(robo.recebidos) === JSON.stringify(["mov 100 0 250 1", "stop", "lista"]), "comandos em ordem e sem alteração", JSON.stringify(robo.recebidos));
robo.recebidos.length = 0;
await pagina.evaluate(async () => { await enviar("go"); });
confere(await ate(() => robo.recebidos.length === 1), "ENTER vira um /cmd vazio ou o comando digitado");
// rajada de mov: só o último fica pendente, e o stop final nunca se perde
robo.recebidos.length = 0;
await pagina.evaluate(() => { for (let i = 1; i <= 30; i++) enviar(`mov ${i} 0 250`, true); enviar("stop", true); });
confere(await ate(() => robo.recebidos[robo.recebidos.length - 1] === "stop"), "rajada de mov termina com o stop entregue", `${robo.recebidos.length} comandos`);
confere(robo.recebidos.length <= 31, "rajada de mov não acumula fila alem do enviado");

// fundo dos ToF: o botão manda "fundo" e a faixa gravada aparece na coluna da calibração do sensor
robo.recebidos.length = 0;
await pagina.click('button[data-cmd="fundo"]');
confere(await ate(() => robo.recebidos.includes("fundo")), "Aprender com nada na frente manda fundo");
await pagina.click('button[data-cmd="tofdiag"]');
confere(await ate(() => robo.recebidos.includes("tofdiag")), "Diagnóstico dos ToF manda tofdiag");
await pagina.click('button[data-cmd="tofiltro 0"]');
confere(await ate(() => robo.recebidos.includes("tofiltro 0")), "Desligar o filtro manda tofiltro 0");
robo.cfg = { fundo: { LE: [27, 63] } };
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => /fundo 27–63 mm/.test(await pagina.textContent("#ca3"))), "o fundo do LE aparece na tabela (fundo 27–63 mm)");
confere(!/fundo/.test(await pagina.textContent("#ca0")), "e os outros sensores ficam sem");
confere(!/sinal/.test(await pagina.textContent("#ca0")), "C com 7 campos: sem sinal mínimo");
robo.cfg = { fundo: { LE: [27, 63] }, sinal: { FE: 0.49 } };
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => /sinal ≥ 0,49 MCPS/.test(await pagina.textContent("#ca0"))), "o sinal mínimo do FE aparece na tabela (sinal ≥ 0,49 MCPS)");
confere(!/sinal/.test(await pagina.textContent("#ca3")) && /fundo 27–63 mm/.test(await pagina.textContent("#ca3")), "o LE mostra só o fundo");
robo.cfg = {};
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => !/fundo/.test(await pagina.textContent("#ca3"))), "firmware sem fundo (C antiga): nada aparece");

// calibração dos ToF no dojô, passo a passo: vazio, depois perto e longe de cada sensor, com o alvo tracejado no radar
const nGeo = await pagina.evaluate(() => S.geo.length);
const geo0 = await pagina.evaluate(() => S.geo[0].n), geo1 = await pagina.evaluate(() => S.geo[1].n);
robo.recebidos.length = 0;
confere(/sem nada no dojô/.test(await pagina.textContent("#tcPasso")) && !(await pagina.isDisabled("#tcVai")), "calibração no dojô: começa no passo sem nada no dojô");
await pagina.click("#tcVai");
confere(await ate(() => robo.recebidos.includes("tofcal vazio")), "o primeiro passo manda tofcal vazio");
confere(await ate(async () => new RegExp(`${geo0}, perto`).test(await pagina.textContent("#tcPasso"))), "com o ok do robô passa para o primeiro sensor, perto", await pagina.textContent("#tcPasso"));
confere(/5 cm/.test(await pagina.textContent("#tcTexto")), "e pede o adversário a 5 cm do quadradinho preto");
await pagina.click("#tcVai");
confere(await ate(() => robo.recebidos.includes(`tofcal perto ${geo0}`)), `manda tofcal perto ${geo0}`);
confere(await ate(async () => new RegExp(`${geo0}, longe`).test(await pagina.textContent("#tcPasso"))), "e depois pede o longe do mesmo sensor");
const longeTxt = await pagina.textContent("#tcTexto");
confere(/faixa branca/.test(longeTxt) && /\d+,\d cm/.test(longeTxt), "o longe diz a distância da lente em cm (face de fora onde começa a faixa branca)", longeTxt.slice(-80));
robo.cfg = { tcAviso: true };
await pagina.click("#tcVai");
confere(await ate(() => robo.recebidos.includes(`tofcal longe ${geo0}`)), `manda tofcal longe ${geo0}`);
confere(await ate(async () => new RegExp(`${geo1}, perto`).test(await pagina.textContent("#tcPasso"))), "e passa para o segundo sensor");
confere(await ate(async () => /Aviso: tofcal longe/.test(await pagina.textContent("#tcErro"))), "o aviso que chega depois do ok aparece no cartão");
confere(await ate(async () => /adversário até 48 cm/.test(await pagina.textContent("#ca0"))), "a tabela mostra até onde o sensor vê o adversário (C com 9 campos)");
robo.cfg = { tcNaoVe: geo1 };
await pagina.click("#tcVai");
confere(await ate(async () => /nao viu o adversario/.test(await pagina.textContent("#tcErro"))), "sensor que não vê: o erro aparece e o passo fica");
confere(new RegExp(`${geo1}, perto`).test(await pagina.textContent("#tcPasso")), "e continua no mesmo sensor");
robo.cfg = {};
for (let k = 1; k < nGeo; k++) await pagina.click("#tcPula");
confere(await ate(async () => /Pronto/.test(await pagina.textContent("#tcPasso"))), "pulando os outros sensores chega ao fim");
await pagina.click("#tcRecomeca");
confere(/sem nada no dojô/.test(await pagina.textContent("#tcPasso")), "Recomeçar volta ao primeiro passo");
robo.tcAlvo = {};
const s1Cal = robo.recebidos.filter((c) => c === "s1").length;   // o cabeçalho de novo, com a C sem o alcance do adversário
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(() => robo.recebidos.filter((c) => c === "s1").length === s1Cal + 1), "o painel pede o cabeçalho de novo depois da calibração");

// recalibrar um sensor só (10/11): o botão do sensor mostra o que está gravado nele, e Recomeçar só dele faz os três
// passos só nele; o progresso fica no robô (linha T) e sobrevive ao refresh da página e à queda do fluxo no meio da medida
const geo2 = await pagina.evaluate(() => S.geo[2].n);
confere(await pagina.isVisible("#tcSel"), "com a linha T do robô, aparecem os botões dos sensores");
await pagina.click('#tcSel button[data-v="2"]');
confere(await ate(async () => new RegExp(`${geo2} gravado no robô`).test(await pagina.textContent("#tcVer"))), `o botão do ${geo2} mostra a calibração gravada dele`);
confere((await pagina.textContent("#tcRecomeca")) === `Recomeçar só o ${geo2}`, "o Recomeçar vira só desse sensor", await pagina.textContent("#tcRecomeca"));
const pAntes = robo.tc.p.slice();
robo.recebidos.length = 0;
await pagina.click("#tcRecomeca");
confere(await ate(() => robo.recebidos.includes(`tofcal recomeca ${geo2}`)), `manda tofcal recomeca ${geo2}`);
confere(await ate(async () => new RegExp(`Passo 1 do ${geo2}`).test(await pagina.textContent("#tcPasso"))), "e volta ao passo 1 só desse sensor", await pagina.textContent("#tcPasso"));
await pagina.click("#tcVai");
confere(await ate(() => robo.recebidos.includes(`tofcal vazio ${geo2}`)), `o passo 1 manda tofcal vazio ${geo2}`);
confere(await ate(async () => new RegExp(`Passo 2 do ${geo2}: perto`).test(await pagina.textContent("#tcPasso"))), "depois, o perto do mesmo sensor", await pagina.textContent("#tcPasso"));
// refresh da página no meio da rodada
await pagina.reload();
await pagina.selectOption("#selCon", "wifi");
await pagina.fill("#ip", "127.0.0.1:" + robo.porta());
await pagina.click("#bConn");
confere(await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado"), "depois do refresh, conecta de novo");
confere(await ate(async () => new RegExp(`Passo 2 do ${geo2}: perto`).test(await pagina.textContent("#tcPasso"))), "e continua no perto do mesmo sensor (progresso gravado no robô)", await pagina.textContent("#tcPasso"));
confere(await pagina.evaluate((n) => TC.ver === 2 && document.querySelector('#tcSel button.sel').textContent.startsWith(n), geo2), "com o sensor da rodada escolhido nos botões");
// o fluxo cai no meio da medida: o robô termina e grava; ao reconectar, o painel segue para o longe
robo.tcDemora = 1500;
await pagina.click("#tcVai");
confere(await ate(() => robo.recebidos.includes(`tofcal perto ${geo2}`)), `manda tofcal perto ${geo2}`);
await espera(200);
robo.derrubaFluxos();
confere(await ate(async () => new RegExp(`Passo 3 do ${geo2}: longe`).test(await pagina.textContent("#tcPasso")), 8000), "a conexão caiu no meio da medida: ao reconectar, o painel segue para o longe", await pagina.textContent("#tcPasso"));
robo.tcDemora = 300;
await pagina.click("#tcVai");
confere(await ate(async () => new RegExp(`Pronto: ${geo2}`).test(await pagina.textContent("#tcPasso"))), `e termina a rodada só do ${geo2}`, await pagina.textContent("#tcPasso"));
confere(robo.tc.p.every((q, k) => k === 2 ? q === 7 : q === pAntes[k]), "os outros sensores ficaram como estavam", JSON.stringify(robo.tc.p));
// Recomeçar todos volta à rodada de todos os sensores
await pagina.click('#tcSel button[data-v="-1"]');
confere((await pagina.textContent("#tcRecomeca")) === "Recomeçar todos", "o botão Todos volta o Recomeçar para todos");
await pagina.click("#tcRecomeca");
confere(await ate(() => robo.recebidos.includes("tofcal recomeca")), "manda tofcal recomeca");
confere(await ate(async () => /^Passo 1: sem nada no dojô/.test(await pagina.textContent("#tcPasso"))), "e volta ao passo 1 de todos");
// pular um passo na rodada de um sensor
await pagina.click('#tcSel button[data-v="1"]');
await pagina.click("#tcRecomeca");
const geo1b = await pagina.evaluate(() => S.geo[1].n);
confere(await ate(async () => new RegExp(`Passo 1 do ${geo1b}`).test(await pagina.textContent("#tcPasso"))), `rodada só do ${geo1b}`);
confere((await pagina.textContent("#tcPula")) === "Pular este passo", "na rodada de um sensor, o botão pula só o passo");
await pagina.click("#tcPula");
confere(await ate(() => robo.recebidos.includes(`tofcal pula ${geo1b} vazio`)), `manda tofcal pula ${geo1b} vazio`);
confere(await ate(async () => new RegExp(`Passo 2 do ${geo1b}: perto`).test(await pagina.textContent("#tcPasso"))), "e passa ao perto");
// firmware antigo, sem a linha T: os botões dos sensores somem e o passo a passo continua só no painel
await pagina.click('#tcSel button[data-v="-1"]');
await pagina.click("#tcRecomeca");
confere(await ate(async () => /^Passo 1: sem nada no dojô/.test(await pagina.textContent("#tcPasso"))), "Recomeçar todos de novo");
robo.cfg = {semTc: true};
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => !(await pagina.isVisible("#tcSel"))), "firmware sem a linha T: os botões dos sensores somem");
robo.recebidos.length = 0;
await pagina.click("#tcVai");
confere(await ate(() => robo.recebidos.includes("tofcal vazio")), "e o passo a passo continua: manda tofcal vazio");
confere(await ate(async () => new RegExp(`${geo0}, perto`).test(await pagina.textContent("#tcPasso"))), "e anda sozinho no painel", await pagina.textContent("#tcPasso"));
robo.cfg = {};
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => await pagina.isVisible("#tcSel")), "com a linha T de volta, os botões voltam");

// o fluxo cai e o navegador reconecta; o painel pede o cabeçalho de novo
const s1Antes = robo.recebidos.filter((c) => c === "s1").length;
robo.derrubaFluxos();
confere(await ate(async () => /reconectando/.test(await pagina.textContent("#status")), 3000), "fluxo derrubado: o painel mostra que está reconectando");
confere(await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado", 6000), "o navegador reconecta sozinho");
confere(await ate(() => robo.recebidos.filter((c) => c === "s1").length === s1Antes + 1), "depois de reconectar pede s1 de novo");

// cabeçalho que chega sem as linhas do último ToF (a rede perdeu): a lista não encolhe e o painel pede o s1 de novo sozinho.
// Até 10/11 o painel refazia a lista a cada G,0 e o último sensor (o TD, com 7 ToF) sumia: "ToF 6/6" até o robô reiniciar
const nTof = await pagina.evaluate(() => S.geo.length), nomeUlt = await pagina.evaluate(() => S.geo[S.geo.length - 1].n);
const s1Perde = robo.recebidos.filter((c) => c === "s1").length;
await ate(() => pagina.evaluate(() => !CAB.aberto));
robo.perdeCab = 1;
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(() => robo.recebidos.filter((c) => c === "s1").length === s1Perde + 2), "cabeçalho sem o último ToF: o painel pede o s1 de novo sozinho");
confere(await ate(async () => /cabeçalho do robô chegou incompleto \(faltou G,\d I,\d C,\d\)/.test(await pagina.textContent("#term"))), "e diz no terminal o que faltou");
await espera(400);
confere(await pagina.evaluate((n) => S.geo.length === n && S.geo.every((g) => !g.falta), nTof), "a lista de ToF não encolheu", `${nTof} ToF`);
confere(await pagina.evaluate((n) => S.geo[S.geo.length - 1].n === n, nomeUlt), `o último ToF (${nomeUlt}) continua na tabela`);
confere(await ate(async () => (await pagina.textContent("#pSaude")) === `ToF ${nTof}/${nTof}`), `o indicador mostra ToF ${nTof}/${nTof}`, await pagina.textContent("#pSaude"));
// rede que perde sempre: no máximo 3 pedidos seguidos e um aviso, sem laço infinito
const s1Sempre = robo.recebidos.filter((c) => c === "s1").length;
robo.perdeCab = 99;
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => /chegou incompleto 4 vezes seguidas/.test(await pagina.textContent("#term")), 8000), "cabeçalho sempre incompleto: o painel desiste depois de 3 pedidos e explica");
await espera(1500);
confere(robo.recebidos.filter((c) => c === "s1").length === s1Sempre + 4, "e não fica pedindo sem parar", `${robo.recebidos.filter((c) => c === "s1").length - s1Sempre} s1`);
robo.perdeCab = 0;
confere(await pagina.evaluate((n) => S.geo.length === n, nTof), "mesmo assim a lista de ToF continua inteira");

// desconectar manda s0 e solta a escolha
robo.recebidos.length = 0;
await pagina.click("#bDisc");
confere(await ate(() => robo.recebidos.includes("s0")), "Desconectar manda s0");
confere(await ate(async () => (await pagina.textContent("#status")) === "desconectado"), "volta a desconectado");
confere(!(await pagina.isDisabled("#selCon")), "a escolha USB ou Wi-Fi destrava");

confere(erros.length === 0, "nenhum erro de JavaScript na página", erros.slice(0, 3).join(" | "));
await navegador.close();
robo.fecha();
console.log(falhas ? `\nERRO: ${falhas} falha(s)` : "\nOK: 0 falha(s)");
process.exit(falhas ? 1 : 0);
