// smoke_robo_real.mjs
// Teste do painel no navegador (Chromium sem tela) contra o servidor de verdade do firmware: o teste/painel/robo_real
// (telemetria.cpp compilado no computador, porta 8080) entrega o painel em http://127.0.0.1:8080/, e a página, aberta
// por esse endereço como o celular abre http://192.168.4.1, escolhe o Wi-Fi e conecta sozinha no mesmo endereço,
// recebe o cabeçalho e os quadros, manda comandos (um go atrasado pela rede é ignorado) e reconecta depois de desconectar.
// Uso: node teste/painel/smoke_robo_real.mjs teste/painel/robo_real
import { spawn } from "node:child_process";
import { createRequire } from "node:module";
const requer = createRequire(import.meta.url);
let pw;
try { pw = requer("playwright"); } catch { pw = requer("playwright-core"); }
const lancamento = { headless: true, args: ["--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--no-sandbox"] };
if (process.env.CHROME_PATH) lancamento.executablePath = process.env.CHROME_PATH;

let falhas = 0;
const confere = (ok, oque, extra = "") => { console.log(`${ok ? "ok   " : "FALHA"}  ${oque}${extra ? "  " + extra : ""}`); if (!ok) falhas++; };
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
async function ate(cond, ms = 8000) { const t = Date.now(); while (Date.now() - t < ms) { if (await cond()) return true; await espera(50); } return false; }

const robo = spawn(process.argv[2] || "teste/painel/robo_real", [], { stdio: ["ignore", "ignore", "pipe"] });
let logRobo = "";
robo.stderr.on("data", (d) => { logRobo += d.toString(); });
await espera(500);
const navegador = await pw.chromium.launch(lancamento);
try {
  const pagina = await navegador.newPage();
  const erros = [];
  pagina.on("pageerror", (e) => erros.push(String(e)));
  pagina.on("console", (m) => { if (m.type() === "error" && !/WebGL|GPU|GL_|Failed to load resource|net::ERR/.test(m.text())) erros.push(m.text()); });
  const t0 = Date.now();
  const resp = await pagina.goto("http://127.0.0.1:8080/", { waitUntil: "load", timeout: 20000 });
  confere(resp && resp.status() === 200, "o robô entrega o painel em /", resp ? String(resp.status()) : "sem resposta");
  confere(resp && /gzip/.test(resp.headers()["content-encoding"] || ""), "comprimido em gzip");
  confere(await pagina.evaluate(() => typeof THREE === "undefined" && typeof conectar === "function" && !!$("b3d")),
          "a página leve carrega (código do painel, sem o three.js, com o botão da vista 3D)", `${Date.now() - t0} ms`);
  confere(await pagina.evaluate(() => PELO_ROBO && $("selCon").value === "wifi" && $("ip").value === location.host), "aberta pelo robô: Wi-Fi escolhido e o endereço da página");
  confere(await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado", 10000), "conecta sozinha, sem clicar");
  confere(await ate(() => pagina.evaluate(() => S.geo.length === 5 && S.bg.length === 4 && !!S.cfg)), "recebe o cabeçalho (5 ToF, 4 sensores de linha, linha F)");
  await espera(2500);
  const hz = await pagina.evaluate(() => rede.hz);
  confere(hz > 5, "os quadros chegam (Wi-Fi leve, uns 10 por segundo)", hz.toFixed(0) + " Hz");
  await pagina.fill("#cmd", "help"); await pagina.press("#cmd", "Enter");
  confere(await ate(async () => /# recebido: help/.test(await pagina.textContent("#term"))), "um comando digitado chega ao robô e a resposta volta");
  // um go dado há 5 s (como um clique preso na fila do Wi-Fi) chega atrasado: o robô ignora e avisa; o go na hora vale
  await ate(() => pagina.evaluate(() => performance.now() > 6500), 10000);   // a página precisa existir há mais de 5 s
  await pagina.evaluate(() => { wifiFila.push({c: "go", t: Math.round(performance.now()) - 5000}); bombaWifi(); });
  confere(await ate(async () => /"go" chegou \d+ ms atrasado/.test(await pagina.textContent("#term"))), "um go atrasado pelo Wi-Fi é ignorado e o terminal avisa");
  confere(!/# recebido: go/.test(await pagina.textContent("#term")), "e o robô não recebe esse go");
  await pagina.evaluate(() => enviar("go"));
  confere(await ate(async () => /# recebido: go/.test(await pagina.textContent("#term"))), "o go dado na hora chega");
  for (let k = 1; k <= 2; k++) {
    await pagina.click("#bDisc"); await espera(400);
    confere((await pagina.textContent("#status")) === "desconectado", `desconecta (${k})`);
    await pagina.click("#bConn");
    confere(await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado"), `conecta de novo pelo botão (${k})`);
  }
  // a vista 3D vem do robô (/3d.js) só quando o botão pede
  await pagina.click("#b3d");
  confere(await ate(() => pagina.evaluate(() => typeof THREE !== "undefined" && tem3d && !$("aviso3d")), 15000),
          "o botão busca a vista 3D no robô (/3d.js) e ela começa");
  // gravação do firmware pelo navegador: o .bin vai num POST /ota e o robô confere e responde
  {
    const fs = await import("node:fs"), os = await import("node:os"), path = await import("node:path");
    const bin = path.join(os.tmpdir(), "sumo_esp32.ino.bin");
    const dados = Buffer.alloc(120000, 7); dados[0] = 0xE9;
    fs.writeFileSync(bin, dados);
    await pagina.setInputFiles("#otaArq", bin);
    confere(await ate(() => pagina.evaluate(() => !$("otaGrava").disabled)), "gravação pelo Wi-Fi: o botão libera com o arquivo escolhido");
    await pagina.click("#otaGrava");
    confere(await ate(async () => /gravado/.test(await pagina.textContent("#otaTxt")), 15000), "gravação pelo Wi-Fi: o robô recebe, confere e responde",
            await pagina.textContent("#otaTxt"));
    confere(/OTA pelo navegador: recebendo 120000 bytes/.test(logRobo), "e o terminal do robô mostra a gravação");
    await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado", 10000);
  }
  // recarregar a página (como o celular faz ao voltar para o navegador) também funciona
  await pagina.reload({ waitUntil: "load" });
  confere(await ate(async () => (await pagina.textContent("#status")) === "Wi-Fi conectado", 10000), "recarregada, conecta sozinha de novo");
  confere(erros.length === 0, "sem erro de JavaScript", erros.slice(0, 2).join(" | "));
} finally {
  await navegador.close();
  robo.kill();
}
if (falhas) console.log("\nlog do robô (fim):\n" + logRobo.slice(-1500));
console.log(falhas ? `\nERRO: ${falhas} falha(s)` : "\nOK: 0 falha(s)");
process.exit(falhas ? 1 : 0);
