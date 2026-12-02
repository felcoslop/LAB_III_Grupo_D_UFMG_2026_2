// smoke_opcoes.mjs
// Teste no navegador (Chromium sem tela) contra o robô de mentira (robo_falso.mjs) do cartão "Opções do robô": modo autônomo,
// sensores de linha da frente (CAD ou de lado), 5 ou 7 ToF, contagem girando, Wi-Fi na luta e telemetria leve do Wi-Fi. Cada seletor manda "ajuste NOME VALOR",
// o robô reenvia o cabeçalho (linha F, R e G) e o painel mostra o valor em uso; trocar a quantidade de ToF reinicia o robô, o fluxo
// cai e o painel reconecta sozinho com 5 ou 7 sensores na tabela. Fora de ESPERA os seletores ficam travados.
// Uso: node teste/painel/smoke_opcoes.mjs   (precisa de "playwright" ou "playwright-core"; CHROME_PATH aponta o Chrome)
import path from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { iniciaRoboFalso } from "./robo_falso.mjs";

const aqui = path.dirname(fileURLToPath(import.meta.url));
const painelHtml = path.resolve(aqui, "..", "..", "painel", "painel_sumo.html");
const requer = createRequire(import.meta.url);
let pw;
try { pw = requer("playwright"); } catch { pw = requer("playwright-core"); }
const lancamento = { headless: true, args: ["--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--no-sandbox"] };
if (process.env.CHROME_PATH) lancamento.executablePath = process.env.CHROME_PATH;

let falhas = 0;
const confere = (ok, oque, extra = "") => { console.log(`${ok ? "ok   " : "FALHA"}  ${oque}${extra ? "  " + extra : ""}`); if (!ok) falhas++; };
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
async function ate(cond, ms = 6000) { const t = Date.now(); while (Date.now() - t < ms) { if (await cond()) return true; await espera(40); } return false; }
const texto = (pagina, sel) => pagina.textContent(sel);
// botão pressionado de um seletor (data-aj) e o valor dele
// valor do botão marcado: número quando é número ("7" vira 7) e texto quando não é ("5t")
const marcado = (pagina, nome) => pagina.evaluate((n) => { const b = document.querySelector(`#cardAj .seg[data-aj=${n}] button[aria-pressed=true]`); return b ? (/^\d+$/.test(b.dataset.v) ? +b.dataset.v : b.dataset.v) : null; }, nome);
const clica = (pagina, nome, v) => pagina.click(`#cardAj .seg[data-aj=${nome}] button[data-v="${v}"]`);

const robo = await iniciaRoboFalso();
const navegador = await pw.chromium.launch(lancamento);
const pagina = await navegador.newPage({ viewport: { width: 1400, height: 1000 } });
const erros = [];
pagina.on("pageerror", (e) => erros.push(String(e)));
pagina.on("console", (m) => { if (m.type() === "error" && !/WebGL|GPU|GL_|Failed to load resource|net::ERR/.test(m.text())) erros.push(m.text()); });
await pagina.goto("file://" + painelHtml);

// sem conexão: tudo travado e o aviso pede a conexão
confere((await pagina.locator("#cardAj .seg button:disabled").count()) === 13, "sem conexão os 13 botões de opção ficam travados");
confere(/Conecte ao robô/.test(await texto(pagina, "#ajNota")) && (await texto(pagina, "#ajPill")) === "sem robô", "e o cartão pede a conexão");
confere(!/GEOMETRIA_BANCADA|QTD_TOF|AUTO_START/.test(await texto(pagina, "#tbCfg")), "o guia do config.h não lista mais AUTO_START, QTD_TOF nem GEOMETRIA_BANCADA");

await pagina.selectOption("#selCon", "wifi");
await pagina.fill("#ip", "127.0.0.1:" + robo.porta());
await pagina.click("#bConn");
confere(await ate(async () => (await texto(pagina, "#status")) === "Wi-Fi conectado"), "conecta pelo Wi-Fi");
confere(await ate(() => pagina.evaluate(() => S.cfg && S.cfg.opcoes && S.estado === 0)), "recebe a linha F com as opções e o estado ESPERA");
confere((await pagina.locator("#cardAj .seg button:disabled").count()) === 0 && (await texto(pagina, "#ajPill")) === "no robô", "conectado em ESPERA: os seletores liberam");
confere((await marcado(pagina, "auto")) === 0 && (await marcado(pagina, "linha")) === 0 && (await marcado(pagina, "tof")) === 5 &&
        (await marcado(pagina, "alinha")) === 0 && (await marcado(pagina, "wifi")) === 0 && (await marcado(pagina, "leve")) === 0,
        "valores do robô de mentira marcados: autônomo desligado, linha no CAD, 5 ToF, contagem parada, Wi-Fi desliga ao largar, telemetria completa");
confere((await pagina.locator("#cardAj .seg[data-aj=fim]").count()) === 0, "não existe mais a opção de fim de luta pela borda: o robô nunca para sozinho");
confere((await pagina.evaluate(() => S.geo.length)) === 5 && (await pagina.evaluate(() => S.bg[0].x + "," + S.bg[0].y)) === "71,62", "tabela com 5 ToF e BFE na posição do CAD");

// modo autônomo
robo.recebidos.length = 0;
await clica(pagina, "auto", 1);
confere(await ate(() => robo.recebidos.includes("ajuste auto 1")), "modo autônomo Ligado manda ajuste auto 1");
confere(await ate(async () => (await marcado(pagina, "auto")) === 1), "o robô confirma e o painel marca Ligado");
confere(await ate(async () => /Modo autônomo ligado: da próxima vez/.test(await texto(pagina, "#ajNota"))), "e explica que vale quando o robô for ligado de novo", (await texto(pagina, "#ajNota")).slice(0, 90));
confere(/Modo autônomo ligado/.test(await texto(pagina, "#term")), "o terminal avisa do modo autônomo ligado");
await clica(pagina, "auto", 0);
confere(await ate(async () => (await marcado(pagina, "auto")) === 0), "Desligado volta a marcar");

// sensores de linha da frente
await clica(pagina, "linha", 1);
confere(await ate(() => robo.recebidos.includes("ajuste linha 1")), "De lado (90°) manda ajuste linha 1");
confere(await ate(() => pagina.evaluate(() => S.bg[0].x === 83 && S.bg[0].y === 93 && S.bg[1].y === -93 && S.bg[2].x === -24)),
        "BFE vai para y positivo e BFD para y negativo, e os de trás não mudam");
confere((await marcado(pagina, "linha")) === 1, "painel marca De lado");
await clica(pagina, "linha", 0);
confere(await ate(() => pagina.evaluate(() => S.bg[0].x === 71 && S.bg[0].y === 62)), "Como no CAD devolve a posição do CAD");

// contagem girando e Wi-Fi na luta: avisam do regulamento
await clica(pagina, "alinha", 1);
confere(await ate(() => robo.recebidos.includes("ajuste alinha 1")) && await ate(async () => (await marcado(pagina, "alinha")) === 1), "contagem Gira até alinhar: manda e marca");
confere(/regulamento da CoRA/.test(await texto(pagina, "#ajNota")), "e lembra do regulamento da CoRA");
await clica(pagina, "wifi", 1);
confere(await ate(() => robo.recebidos.includes("ajuste wifi 1")) && await ate(async () => (await marcado(pagina, "wifi")) === 1), "Wi-Fi Fica ligado: manda e marca");
confere(/proíbe rádio durante a luta/.test(await texto(pagina, "#ajNota")), "e lembra que o regulamento proíbe rádio na luta");
await clica(pagina, "alinha", 0); await clica(pagina, "wifi", 0);
confere(await ate(async () => (await marcado(pagina, "alinha")) === 0 && (await marcado(pagina, "wifi")) === 0), "voltam a Parado e Desliga ao largar");

// firmware com USAR_WIFI 0: a opção de Wi-Fi na luta avisa que não existe rádio
robo.cfg = { wifi: 0 };
await clica(pagina, "wifi", 1);
confere(await ate(async () => /USAR_WIFI 0/.test(await texto(pagina, "#ajNota"))), "firmware com USAR_WIFI 0: o aviso diz que não existe rádio");
await clica(pagina, "wifi", 0);
robo.cfg = {};
await ate(async () => (await marcado(pagina, "wifi")) === 0);

// Wi-Fi leve: o robô corta o stream (D a 10 Hz) e o painel mostra a taxa sem contar perdas
const taxa = () => pagina.evaluate(() => rede.hz);
await pagina.evaluate(() => { window.__nM = 0; const o = dadosMapa; dadosMapa = function (p) { window.__nM++; return o(p); }; });      // conta os quadros do mapa
const contaM = async (ms) => { await pagina.evaluate(() => { window.__nM = 0; }); await espera(ms); return pagina.evaluate(() => window.__nM); };
confere(await ate(async () => (await taxa()) > 30, 6000), "telemetria completa: o painel recebe mais de 30 quadros por segundo", String(Math.round(await taxa())));
confere(/perdas/.test(await texto(pagina, "#pRede")), "e a pílula da rede mostra as perdas");
const mCompleto = await contaM(2000);
confere(mCompleto >= 6 && mCompleto <= 10, "completa: o mapa chega a 4 por segundo (8 em 2 s)", String(mCompleto));
robo.recebidos.length = 0;
await clica(pagina, "leve", 1);
confere(await ate(() => robo.recebidos.includes("ajuste leve 1")) && await ate(async () => (await marcado(pagina, "leve")) === 1), "Telemetria Leve: manda ajuste leve 1 e marca");
confere(await ate(async () => { const t = await taxa(); return t >= 6 && t <= 14; }, 6000), "no leve o painel recebe uns 10 quadros por segundo", String(Math.round(await taxa())));
confere(await ate(async () => /^Wi-Fi leve · \d+ Hz$/.test(await texto(pagina, "#pRede"))), "a pílula mostra Wi-Fi leve e a taxa, sem perdas falsas", await texto(pagina, "#pRede"));
confere(await ate(async () => /Wi-Fi leve: o painel recebe os dados dos sensores a 10 Hz e o mapa de probabilidade a 2 Hz/.test(await texto(pagina, "#ajNota"))), "a nota explica o que muda (sensores a 10 Hz e mapa a 2 Hz)");
await espera(600);
const mLeve = await contaM(2000);
confere(mLeve >= 2 && mLeve <= 6 && mLeve < mCompleto, "leve: o mapa de probabilidade continua chegando, a 2 por segundo (4 em 2 s)", String(mLeve));
confere(await pagina.evaluate(() => !!S.mapa && performance.now() - S.mapa.t < 800), "e o mapa na tela está fresco (menos de 0,8 s), sem esmaecer");
confere(await pagina.evaluate(() => rede.tot === 0 && rede.perd === 0), "e nenhum pacote conta como perdido");
// o controle remoto e os comandos continuam passando no leve
robo.recebidos.length = 0;
await pagina.evaluate(() => { enviar("mov 100 0 250 3", true); });
confere(await ate(() => robo.recebidos.includes("mov 100 0 250 3")), "no leve os comandos de movimento chegam ao robô");
await clica(pagina, "leve", 0);
confere(await ate(async () => (await marcado(pagina, "leve")) === 0) && await ate(async () => (await taxa()) > 30, 6000), "Telemetria Completa volta aos 50 quadros por segundo", String(Math.round(await taxa())));
// firmware sem a opção (linha F de 10 campos): o seletor trava e avisa
robo.cfg = { semLeve: true };
await clica(pagina, "auto", 1); await clica(pagina, "auto", 0);
confere(await ate(async () => (await pagina.locator("#cardAj .seg[data-aj=leve] button:disabled").count()) === 2), "firmware sem o Wi-Fi leve: os dois botões de telemetria travam");
confere(await ate(async () => /ainda não tem o Wi-Fi leve/.test(await texto(pagina, "#ajNota"))), "e a nota manda gravar o firmware atual");
robo.cfg = {};
await clica(pagina, "auto", 1); await clica(pagina, "auto", 0);
await ate(async () => (await pagina.locator("#cardAj .seg[data-aj=leve] button:disabled").count()) === 0);

// 7 sensores: o robô reinicia, o fluxo cai e o painel reconecta com 7 na tabela
robo.recebidos.length = 0;
const reiniciosAntes = robo.reinicios;
await clica(pagina, "tof", 7);
confere(await ate(() => robo.recebidos.includes("ajuste tof 7")), "7 sensores manda ajuste tof 7");
confere(await ate(() => robo.reinicios === reiniciosAntes + 1), "o robô avisa e reinicia (o fluxo cai)");
confere(await ate(async () => (await pagina.evaluate(() => S.cfg && S.cfg.tof === 7 && S.geo.length === 7 && conectado)), 12000), "o painel reconecta sozinho e passa a ter 7 ToF na tabela");
confere((await marcado(pagina, "tof")) === 7, "e marca 7 sensores");
confere(await ate(() => pagina.evaluate(() => S.v.length === 7)), "os quadros D de 7 sensores são lidos");
// de volta para 5: a tabela não pode guardar TE e TD
await clica(pagina, "tof", 5);
confere(await ate(async () => (await pagina.evaluate(() => S.cfg && S.cfg.tof === 5 && S.geo.length === 5 && conectado)), 12000), "5 sensores: reconecta e a tabela perde TE e TD");
confere(await ate(async () => (await marcado(pagina, "tof")) === 5), "e marca 5 sensores");
robo.recebidos.length = 0;
await clica(pagina, "tof", 5);
await espera(200);
confere(!robo.recebidos.some((c) => c.startsWith("ajuste tof")), "clicar no valor que já está em uso não manda nada");
// 5 com o par de trás (5t): FE, FC, FD, TE e TD, sem as laterais
const reinicios5t = robo.reinicios;
await clica(pagina, "tof", "5t");
confere(await ate(() => robo.recebidos.includes("ajuste tof 5t")), "5: frente e trás manda ajuste tof 5t");
confere(await ate(() => robo.reinicios === reinicios5t + 1), "o robô reinicia também nessa troca");
confere(await ate(async () => (await pagina.evaluate(() => S.cfg && S.cfg.tof === 5 && S.cfg.tofTras && S.geo.length === 5 && conectado)), 12000),
        "o painel reconecta com 5 ToF e a escolha do par de trás");
const nomes5t = await pagina.evaluate(() => S.geo.map((g) => g.n).join(" "));
confere(nomes5t === "FE FC FD TE TD", "a tabela traz FE, FC, FD, TE e TD", nomes5t);
confere(await ate(async () => (await marcado(pagina, "tof")) === "5t"), "e marca 5: frente e trás (e não 5: frente e laterais)");
// a linha G traz a altura da lente e o módulo de pé: o TE e o TD ficam a 25 mm, de pé; os da frente a 18,7 mm, deitados
const geo5t = await pagina.evaluate(() => S.geo.map((g) => `${g.n}:${lenteZ(g)}:${g.pe ? 1 : 0}`).join(" "));
confere(geo5t === "FE:18.7:0 FC:18.7:0 FD:18.7:0 TE:25:1 TD:25:1", "G com a altura da lente e o módulo de pé do TE e do TD", geo5t);
confere(await pagina.evaluate(() => S.corpo.bitola === 126.8 && S.corpo.roda === 32 && S.corpo.rodaL === 20 && S.corpo.t === 31),
        "B com a bitola, o diâmetro e a largura das rodas");
await clica(pagina, "tof", 5);
confere(await ate(async () => (await pagina.evaluate(() => S.cfg && S.cfg.tof === 5 && !S.cfg.tofTras && S.geo.map((g) => g.n).includes("LE") && conectado)), 12000),
        "de volta a 5 com as laterais: LE e LD voltam para a tabela");
// firmware de antes da altura por sensor (G com 6 campos, B sem rodas): todos na altura da lente do B, sem rodas
robo.cfg = { geoAntiga: true };
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(() => pagina.evaluate(() => S.geo.length > 0 && S.geo.every((g) => g.z === null && lenteZ(g) === 18.7) && S.corpo.roda === 0)),
        "firmware antigo: as lentes ficam na altura do B e o painel não desenha rodas");
robo.cfg = {};
await pagina.evaluate(() => enviar("s1", true));
await ate(() => pagina.evaluate(() => S.corpo.roda === 32));
// rastreio (DIP 4, linha A com os campos 15 e 16 desde 17/11): o topo do painel mostra RASTREIO e os ataques cortados
robo.cfg = { rastreio: true };
confere(await ate(async () => /RASTREIO · DIP 0001 .*2 cortes/.test(await texto(pagina, "#pLuta"))),
        "DIP 4 do rastreio ligada: o topo mostra RASTREIO e os ataques cortados", await texto(pagina, "#pLuta"));
robo.cfg = { semRastreio: true };
confere(await ate(async () => /^RUSH · claro · DIP 0000/.test(await texto(pagina, "#pLuta"))),
        "firmware de antes do rastreio (linha A de 14 campos): o topo continua igual", await texto(pagina, "#pLuta"));
robo.cfg = {};
confere(await ate(async () => !/RASTREIO/.test(await texto(pagina, "#pLuta")) && /DIP 0000/.test(await texto(pagina, "#pLuta"))),
        "DIP 4 desligada: sem RASTREIO no topo", await texto(pagina, "#pLuta"));
// firmware sem a escolha 5t (linha F com 12 campos): o botão trava e os outros continuam
robo.cfg = { semToft: true };
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => (await pagina.locator('#cardAj .seg[data-aj=tof] button[data-v="5t"]:disabled').count()) === 1 &&
                              (await pagina.locator("#cardAj .seg[data-aj=tof] button:disabled").count()) === 1),
        "firmware sem a escolha 5t: só esse botão trava");
robo.cfg = {};
await pagina.evaluate(() => enviar("s1", true));
await ate(async () => (await pagina.locator("#cardAj .seg[data-aj=tof] button:disabled").count()) === 0);

// modo de batalha: a chave DIP virtual (um comando por clique, nada contínuo)
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(() => pagina.evaluate(() => S.cfg && S.cfg.dipOk && S.cfg.dip === -1)), "linha F com 15 campos: o painel sabe da chave virtual (dip -1, segue a física)");
confere((await texto(pagina, "#dipPill")) === "chave física" && (await pagina.locator("#cardDip .bmBtn:disabled, #cardDip .bmTg:disabled, #dipChave button:disabled, #dipFis:disabled").count()) === 1, "cartão Modo de batalha: chave física e só 'voltar à física' travado");
robo.recebidos.length = 0;
await pagina.click('#cardDip .bmBtn[data-estr="1"]');
confere(await ate(() => robo.recebidos.includes("ajuste dip 2")), "Flank manda ajuste dip 2 (via 2)");
confere(await ate(async () => (await texto(pagina, "#dipCod")) === "0100" && (await texto(pagina, "#dipPill")) === "escolha do painel"), "o robô confirma: código 0100 e escolha do painel", await texto(pagina, "#dipCod"));
confere(/FLANK · oponente claro$/.test(await texto(pagina, "#dipDec")), "e o texto diz FLANK, oponente claro", await texto(pagina, "#dipDec"));
await pagina.click("#dipRast");
confere(await ate(() => robo.recebidos.includes("ajuste dip 10")) && await ate(async () => /FLANK · oponente claro · RASTREIO/.test(await texto(pagina, "#dipDec"))), "Rastreio liga a via 4 (dip 10) e fica FLANK + RASTREIO");
await pagina.click('#cardDip .bmBtn[data-estr="2"]');
confere(await ate(() => robo.recebidos.includes("ajuste dip 12")), "Fan out mantém o rastreio (dip 12)");
await pagina.click("#dipEsc");
confere(await ate(() => robo.recebidos.includes("ajuste dip 15")) && await ate(async () => /RUSH · oponente escuro · RASTREIO/.test(await texto(pagina, "#dipDec"))), "Oponente escuro com rastreio: chave toda para cima (dip 15), Rush");
await pagina.click("#dipRast");
confere(await ate(() => robo.recebidos.includes("ajuste dip 0")) && await ate(async () => /RUSH · oponente escuro$/.test(await texto(pagina, "#dipDec"))), "Tirar o rastreio: 0000, Rush escuro");
await pagina.click('#dipChave button[data-via="2"]');
confere(await ate(() => robo.recebidos.includes("ajuste dip 4")), "a via 3 da chave desenhada alterna o bit 2 (dip 4)");
confere(await ate(async () => (await pagina.locator('#dipChave button[aria-pressed=true]').count()) === 1), "e só essa via aparece ligada");
const antes = robo.recebidos.length;
await pagina.click('#cardDip .bmBtn[data-estr="2"]');
await espera(400);
confere(robo.recebidos.length === antes, "clicar no que já vale não manda nada");
robo.recebidos.length = 0;
await pagina.click("#dipFis");
confere(await ate(() => robo.recebidos.includes("ajuste dip chave")) && await ate(async () => (await texto(pagina, "#dipPill")) === "chave física"), "Voltar a seguir a chave física manda ajuste dip chave");
robo.estado = 2;
confere(await ate(async () => (await pagina.locator("#cardDip .bmBtn:disabled, #cardDip .bmTg:disabled, #dipChave button:disabled, #dipFis:disabled").count()) === 10 && /só muda em ESPERA/.test(await texto(pagina, "#dipNota"))), "em luta o cartão inteiro trava e manda enviar stop");
robo.estado = 0;
confere(await ate(async () => (await pagina.locator("#cardDip .bmBtn:disabled, #cardDip .bmTg:disabled, #dipChave button:disabled, #dipFis:disabled").count()) <= 1), "de volta em ESPERA o cartão libera");
robo.cfg = { semDip: true };
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => (await texto(pagina, "#dipPill")) === "firmware sem esta opção" && (await pagina.locator("#cardDip .bmBtn:disabled, #cardDip .bmTg:disabled, #dipChave button:disabled, #dipFis:disabled").count()) === 10), "firmware sem a chave virtual (F com 13 campos): cartão travado e avisa");
robo.cfg = {};
await pagina.evaluate(() => enviar("s1", true));
await ate(() => pagina.evaluate(() => S.cfg && S.cfg.dipOk));

// calibração dos fios da chave física: cada passo pede uma posição da chave, e o "Pronto" só libera com a leitura certa e
// parada; no fim, o resumo, um único ajuste dipmap e o teste ao vivo
confere(await ate(() => pagina.evaluate(() => S.cfg && S.cfg.fios === "1234")), "linha F com os fios da chave (1234)");
confere(/em ordem \(1234\)/.test(await texto(pagina, "#dipFios")), "o cartão mostra os fios em ordem", await texto(pagina, "#dipFios"));
robo.entradas = 0;
confere(await pagina.locator("#dipCalPasso").isHidden(), "o passo a passo começa fechado");
await pagina.click("#dipCalBt");
confere(!(await pagina.locator("#dipCalPasso").isHidden()), "Calibrar abre o passo a passo");
const ok = () => pagina.locator("#dipCalOk");
// primeiro passo: todas desligadas; com uma entrada ligada o Pronto fica travado e o aviso diz qual
robo.entradas = 2;
confere(await ate(async () => /Ainda tem entrada ligada \(GPIO 14\)/.test(await texto(pagina, "#dipCalAv")) && await ok().isDisabled()),
        "pedindo todas desligadas, com o GPIO 14 ligado: Pronto travado e o aviso", await texto(pagina, "#dipCalAv"));
robo.entradas = 0;
confere(await ate(async () => (await texto(pagina, "#dipCalOk")) === "Pronto, todas desligadas" && !(await ok().isDisabled())), "todas desligadas: Pronto liberado");
// solda fora de ordem: via 1 no GPIO 32 (bit 2), via 2 no GPIO 12 (bit 0), via 3 no GPIO 15 (bit 3), via 4 no GPIO 14 (bit 1)
const solda = [2, 0, 3, 1], nomesE = ["GPIO 12 ou 33", "GPIO 14", "GPIO 32", "GPIO 15"];
robo.recebidos.length = 0;
await ok().click();
for (let v = 0; v < 4; v++) {
  confere(await ate(async () => (await texto(pagina, "#dipCalTxt")) === `Ligue só a via ${v + 1} e confirme.`), `pede para ligar a via ${v + 1}`, await texto(pagina, "#dipCalTxt"));
  confere(await ok().isDisabled(), "sem a via ligada, o Pronto espera");
  robo.entradas = 1 << solda[v];
  confere(await ate(async () => (await texto(pagina, "#dipCalOk")) === `Pronto, via ${v + 1} no ${nomesE[solda[v]]}` && !(await ok().isDisabled())),
          `reconhece a via ${v + 1} no ${nomesE[solda[v]]}`, await texto(pagina, "#dipCalOk"));
  if (v === 1) confere(await pagina.locator("#dipEnt span.on").count() === 1 && (await texto(pagina, "#dipEnt span.on")) === "GPIO 12 ou 33", "a entrada ligada acende no painel");
  await ok().click();
  confere(await ate(async () => (await texto(pagina, "#dipCalTxt")) === `Desligue a via ${v + 1} e confirme.`), `pede para desligar a via ${v + 1}`, await texto(pagina, "#dipCalTxt"));
  robo.entradas = 0;
  confere(await ate(async () => !(await ok().isDisabled())), `via ${v + 1} desligada: Pronto liberado`);
  await ok().click();
}
confere(await ate(async () => /Resumo: via 1 no GPIO 32, via 2 no GPIO 12 ou 33, via 3 no GPIO 15, via 4 no GPIO 14/.test(await texto(pagina, "#dipCalTxt"))),
        "o resumo mostra a solda", await texto(pagina, "#dipCalTxt"));
confere(/via 2 ficou na entrada do GPIO 12/.test(await texto(pagina, "#dipCalAv")), "e avisa da via no GPIO 12 (ou passar o fio para o 33)", await texto(pagina, "#dipCalAv"));
confere(!robo.recebidos.some((c) => c.startsWith("ajuste")), "nada gravado antes do fim");
await ok().click();
confere(await ate(() => robo.recebidos.includes("ajuste dipmap 3142")), "Gravar no robô: um único ajuste dipmap 3142", robo.recebidos.join(" | "));
confere(robo.recebidos.filter((c) => c.startsWith("ajuste")).length === 1, "e nenhum outro ajuste durante a calibração");
confere(await ate(async () => /Fios gravados no robô. Teste agora/.test(await texto(pagina, "#dipCalTxt"))), "o robô confirma e o teste ao vivo aparece", await texto(pagina, "#dipCalTxt"));
confere(/fios da chave 3142: via 1 no GPIO 32/.test(await texto(pagina, "#dipFios")), "o cartão mostra os fios novos", await texto(pagina, "#dipFios"));
await ok().click();
confere(await pagina.locator("#dipCalPasso").isHidden(), "Concluir fecha o passo a passo");
// erros: a mesma entrada para duas vias, duas entradas juntas, e o Voltar um passo
await pagina.click("#dipCalBt");
await ate(async () => !(await ok().isDisabled())); await ok().click();
robo.entradas = 4; await ate(async () => !(await ok().isDisabled())); await ok().click();
robo.entradas = 0; await ate(async () => !(await ok().isDisabled())); await ok().click();
robo.entradas = 4;
confere(await ate(async () => /já é da via 1/.test(await texto(pagina, "#dipCalAv")) && await ok().isDisabled()), "a mesma entrada em duas vias: aviso e Pronto travado", await texto(pagina, "#dipCalAv"));
robo.entradas = 5;
confere(await ate(async () => /Mais de uma entrada ligada/.test(await texto(pagina, "#dipCalAv"))), "duas entradas ligadas pedem só uma via", await texto(pagina, "#dipCalAv"));
robo.entradas = 0;
await pagina.click("#dipCalVolta"); await pagina.click("#dipCalVolta");
confere(await ate(async () => (await texto(pagina, "#dipCalTxt")) === "Ligue só a via 1 e confirme."), "Voltar um passo duas vezes: de volta à via 1", await texto(pagina, "#dipCalTxt"));
await pagina.click("#dipCalCancela");
const fechado = await pagina.locator("#dipCalPasso").isHidden(), fiosAgora = await pagina.evaluate(() => S.cfg.fios);
confere(fechado && fiosAgora === "3142" && !robo.recebidos.some((c) => c.startsWith("ajuste dipmap") && c !== "ajuste dipmap 3142"), "Fechar no meio não grava nada (continua 3142)", `${fechado} ${fiosAgora}`);
robo.cfg = { semFios: true };
await pagina.evaluate(() => enviar("s1", true));
confere(await ate(async () => (await pagina.locator("#dipCalBt:disabled").count()) === 1), "firmware sem a calibração: botão travado");
robo.cfg = {};
await pagina.evaluate(() => enviar("s1", true));
await ate(() => pagina.evaluate(() => S.cfg && S.cfg.fios));

// fora de ESPERA os seletores travam
robo.estado = 2;
confere(await ate(() => pagina.evaluate(() => S.estado === 2)), "robô em BUSCA");
confere(await ate(async () => (await pagina.locator("#cardAj .seg button:disabled").count()) === 13), "em luta os 13 botões travam");
confere(await ate(async () => /só mudam em ESPERA/.test(await texto(pagina, "#ajNota"))), "e a nota manda enviar stop", (await texto(pagina, "#ajNota")).slice(0, 80));
robo.estado = 0;
confere(await ate(async () => (await pagina.locator("#cardAj .seg button:disabled").count()) === 0), "de volta em ESPERA os seletores liberam");

// padrão de fábrica
await clica(pagina, "auto", 1); await clica(pagina, "linha", 1);
await ate(async () => (await marcado(pagina, "auto")) === 1 && (await marcado(pagina, "linha")) === 1);
robo.recebidos.length = 0;
await pagina.click("#ajPadrao");
confere(await ate(() => robo.recebidos.includes("ajuste padrao")), "Voltar ao padrão de fábrica manda ajuste padrao");
confere(await ate(async () => (await marcado(pagina, "auto")) === 0 && (await marcado(pagina, "linha")) === 0 && (await marcado(pagina, "tof")) === 5), "e o painel marca os valores de fábrica");

// desconectar trava de novo
await pagina.click("#bDisc");
confere(await ate(async () => (await pagina.locator("#cardAj .seg button:disabled").count()) === 13 && (await texto(pagina, "#ajPill")) === "sem robô"), "desconectado: os seletores travam outra vez");

confere(erros.length === 0, "nenhum erro de JavaScript na página", erros.slice(0, 3).join(" | "));
await navegador.close();
robo.fecha();
console.log(falhas ? `\nERRO: ${falhas} falha(s)` : "\nOK: 0 falha(s)");
process.exit(falhas ? 1 : 0);
