// robo_falso.mjs
// Servidor HTTP que imita o ESP32 com USAR_WIFI 1 (mesmos caminhos do telemetria.cpp: /ping, /stream em
// Server-Sent Events e /cmd?c=...), para testar o painel no navegador sem o robô. Quando recebe "s1",
// responde com o cabeçalho do protocolo (G, I, C, R, B, E, K, X, F) e passa a mandar os quadros D, Q e A.
// Cada comando recebido fica em "recebidos". O firmware de verdade é testado em teste/unidade/teste_wifi.cpp;
// aqui o que se confere é o lado do navegador.
// Calibração de pista: com "calpista on" o robô de mentira manda uma linha J (janela de 20 ms) por quadro, com as
// leituras da "cena" (servidor.cena) e do "perfil" (servidor.perfil); "bordalim NOME LIM PRETO BRANCO" muda o
// limiar e reenvia o cabeçalho, como o debug.cpp.
// Demonstração de alinhamento: "alinha on S" manda linhas Z (busca, virando, alinhado, em 0,7 s) e "alinha off" fecha com a
// fase 0, como o estados.cpp; "servidor.estado" é o estado da máquina que vai nos quadros D (0 é ESPERA).
// Wi-Fi leve: com "ajuste leve 1" (servidor.aj.leve) o robô de mentira corta o stream como o telemetria.cpp: D a cada 100 ms,
// Q e A a cada 250 ms; a Z e a J passam. O robô de mentira sai de fábrica com leve 0, para os testes de taxa do painel.
// Opções do painel: "ajuste NOME VALOR" (auto, linha, tof, alinha, wifi, leve) muda servidor.aj e reenvia o cabeçalho (linha F com as opções,
// linhas R com os sensores de linha da frente de lado ou no CAD, linhas G com 5 ou 7 ToF), como o debug.cpp; "ajuste tof" diferente do
// em uso avisa, derruba o fluxo e volta com a quantidade nova (o robô reiniciou); "ajuste padrao" volta ao valor de fábrica; fora de
// ESPERA recusa com "! pare o robo antes".
// Controle remoto (/controle): a página vem do painel/controle.html; "/stream?c=1" recebe só o texto e a linha U (servidor.u e o
// estado), a cada 200 ms; a resposta do /cmd e do /ping leva a força do sinal (servidor.rssi); servidor.mudo segura as respostas
// (robô sem resposta) e "go", "stop" e "manobra borda e|d" respondem como o firmware.
import http from "node:http";
import fs from "node:fs";
import path from "node:path";
import {fileURLToPath} from "node:url";
const PAGINA_CONTROLE = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "..", "painel", "controle.html");

export function iniciaRoboFalso(porta = 0) {
  const recebidos = [];
  const fluxos = new Map();           // resposta -> true para a página do controle remoto (/stream?c=1)
  let streamLigado = false, t0 = Date.now(), timer = null, pista = false, seqJ = 0, rng = 12345, alinha = null, tZ = 0;
  const nomes = ["BFE", "BFD", "BTE", "BTD"];
  const aj = {auto: 0, linha: 0, tof: 5, toft: 0, alinha: 0, wifi: 0, leve: 0, dip: -1, dipmap: "1234"};   // toft 1: os 5 ToF são FE, FC, FD, TE e TD
  let ultD = 0, ultQA = 0, ultM = 0;
  const bordas = nomes.map((n) => ({lim: 600, preto: 3000, branco: 450, grav: 0, pista: 0}));
  const rand = () => { rng = (rng * 1664525 + 1013904223) >>> 0; return rng / 4294967296; };
  const gauss = () => { let s = 0; for (let k = 0; k < 6; k++) s += rand(); return (s - 3) / 0.7071; };
  const cors = {"Access-Control-Allow-Origin": "*", "Access-Control-Allow-Private-Network": "true", "Cache-Control": "no-cache"};
  // as linhas de dados não vão para o controle remoto, como no telemetria.cpp
  const manda = (l) => { const dado = /^[DQAMJZ],/.test(l); for (const [r, ctl] of fluxos) if (!(dado && ctl)) r.write(`data: ${l}\n\n`); };
  const mandaControle = (l) => { for (const [r, ctl] of fluxos) if (ctl) r.write(`data: ${l}\n\n`); };

  // progresso da calibração no dojô, como o oponente.cpp: fica no servidor (o "robô"), então sobrevive ao refresh da página
  const tcNomes = () => { const f = {tof: aj.tof, toft: aj.toft}; const t = ["FE", "FC", "FD", "LE", "LD", "TE", "TD"];
                          return f.tof === 5 && f.toft ? ["FE", "FC", "FD", "TE", "TD"] : t.slice(0, f.tof); };
  const linhaT = () => { const tc = servidor.tc, n = tcNomes().length; while (tc.p.length < n) tc.p.push(0);
                         manda(`T,${tc.alvo},${tc.med},${tc.mi},${tc.p.slice(0, n).join(",")}`); };
  const cabecalho = (cfg = {}) => {
    const f = Object.assign({motores: 1, wifi: 1, auto: aj.auto, borda: 1, tof: aj.tof, toft: aj.toft, bancada: 0, radio: 1, linha: aj.linha, alinhaC: aj.alinha, wifiLuta: aj.wifi, leve: aj.leve}, cfg);
    // posição, ângulo, altura da lente e módulo de pé do robô montado (config.h); cfg.geoAntiga imita o firmware de antes
    // da altura por sensor (G com 6 campos e B sem as rodas)
    const todos = [["FE", 83, 33, 20, 20.7, 0], ["FC", 90, 0, 0, 20.7, 0], ["FD", 83, -33, -20, 20.7, 0], ["LE", 54, 72, 90, 20.7, 0],
                   ["LD", 54, -72, -90, 20.7, 0], ["TE", -27, 12, 160, 25, 1], ["TD", -27, -12, -160, 25, 1]];
    const sens = f.tof === 5 && f.toft ? todos.filter(([, , , a]) => Math.abs(a) < 60 || Math.abs(a) > 120) : todos;   // 5t: sem as laterais
    // cfg.fundo = {LE: [27, 63]} imita o fundo gravado pelo comando "fundo" (C com 7 campos) e cfg.sinal = {FE: 0.49} o sinal
    // mínimo aprendido junto (C com 8 campos); sem eles, a C antiga (5 campos). Depois de um "tofcal longe NOME" a C sai
    // com 9 campos, o último até onde o sensor vê o adversário (servidor.tcAlvo)
    // servidor.perdeCab = N: nos próximos N cabeçalhos as linhas G, I e C do último ToF se perdem, como na rede cheia do
    // firmware antes de 10/11 (o G e o R levam a quantidade de sensores desde 10/11; cfg.semTotal imita o firmware de antes)
    const perde = servidor.perdeCab > 0 ? (servidor.perdeCab--, true) : false;
    const nS = Math.min(f.tof, sens.length);
    sens.slice(0, f.tof).forEach(([n, x, y, a, z, pe], i) => {
      if (perde && i === nS - 1) return;
      manda(`G,${i},${n},${x},${y},${a}` + (f.geoAntiga ? "" : `,${z},${pe}` + (f.semTotal ? "" : `,${nS}`))); manda(`I,${i},1`);
      const alvo = Object.keys(servidor.tcAlvo).length > 0;
      manda(`C,${i},1.0000,0.00,0` + (f.fundo || f.sinal || alvo ? `,${((f.fundo || {})[n] || [0, 0]).join(",")}` : "")
            + (f.sinal || alvo ? `,${(((f.sinal || {})[n] || 0)).toFixed(2)}` : "") + (alvo ? `,${servidor.tcAlvo[n] || 0}` : ""));
    });
    const frente = f.linha ? [83, 93] : [71, 62];       // BORDA_LATERAL_X_MM/Y_MM ou a tabela BORDA do config.h
    [["BFE", frente[0], frente[1]], ["BFD", frente[0], -frente[1]], ["BTE", -24, 71], ["BTD", -24, -71]].forEach(([n, x, y], i) => {
      const b = bordas[i];
      manda(`R,${i},${n},${x},${y},2.7,${b.lim},${b.preto},${b.branco},${b.grav},${b.preto > b.branco ? 1 : 0},${b.pista}` + (f.geoAntiga || f.semTotal ? "" : ",4"));
    });
    manda("B,118.00,31.00,74.50,74.50,56.5,20.7,ROBO" + (f.geoAntiga ? "" : ",126.8,32.0,20.0"));
    manda("E,ESPERA,CONTAGEM,BUSCA,MIRA,ATAQUE,FLANCO,ATAQUE_RE,DESTRAVA,RECUO,GIRO_BORDA,AVANCO_BORDA,SAIDA_LATERAL,LEQUE,RASTREIO");
    manda("K,600,0,1,2,3,4,0,0,0,0");
    manda("X,1,152,550,0.25,80,200");
    if (!f.semTc) linhaT();                           // cfg.semTc imita o firmware sem o progresso da calibração (antes de 10/11)
    // cfg.semLeve imita o firmware sem o Wi-Fi leve (F com 10 campos) e cfg.semToft o sem a escolha 5t (12 campos); o campo 11
    // é o reservado (era o fim de luta pela borda, removido) e vale sempre 0
    manda(`F,${f.motores},${f.wifi},${f.auto},${f.borda},${f.tof},${f.bancada},${f.radio},${f.linha},${f.alinhaC},${f.wifiLuta}${f.semLeve ? "" : "," + f.leve}${f.semLeve ? "" : ",0"}${f.semLeve || f.semToft ? "" : "," + (f.tof === 5 && f.toft ? 1 : 0)}${f.semLeve || f.semToft || f.semDip ? "" : "," + aj.dip + ",1"}${f.semLeve || f.semToft || f.semDip || f.semFios ? "" : "," + aj.dipmap}`);
  };
  // uma janela de 20 ms: 20 leituras por sensor, na cena atual. cena = {faixa: ["BTE", "BTD"]} põe esses sensores
  // sobre a faixa branca e os outros sobre o preto. perfil: níveis em mV, ruído, arranhões (probabilidade e nível),
  // módulo invertido (branco = tensão alta) e sinal digital (D0: só 0 V e 3,3 V).
  const janela = () => {
    const p = servidor.perfil, faixa = servidor.cena.faixa || [];
    const v = [];
    nomes.forEach((n) => {
      const naFaixa = faixa.includes(n);
      let mn = Infinity, mx = -Infinity, soma = 0;
      for (let k = 0; k < 20; k++) {
        let x;
        if (p.digital) x = naFaixa ? 0 : 3300;
        else {
          x = (naFaixa ? p.brancoMv : p.pretoMv) + gauss() * p.ruidoMv;
          if (!naFaixa && rand() < p.arranhaoProb / 20) x = p.arranhaoMv + gauss() * p.ruidoMv;   // arranhão claro no preto
          if (naFaixa && rand() < p.sujeiraProb / 20) x = p.sujeiraMv + gauss() * p.ruidoMv;      // pedaço escuro na faixa
          if (p.invertido) x = 4095 - x;
          x = Math.max(0, Math.min(3300, Math.round(x)));
        }
        mn = Math.min(mn, x); mx = Math.max(mx, x); soma += x;
      }
      v.push(mn, mx, Math.round(soma / 20));
    });
    return `J,${seqJ++},20,${v.join(",")}`;
  };
  const quadro = () => {
    const ms = Date.now() - t0;
    // servidor.ruido: medidas que mudam a cada quadro (de 1 a 4 algarismos, ou sem medida), como no robô de verdade, para o
    // teste de que nada pula na tela
    const rz = servidor.ruido, sorteia = (a, b) => Math.round(a + rand() * (b - a));
    const mm = (rz ? Array.from({length: 7}, () => (rand() < 0.3 ? -1 : sorteia(5, 1290))) : [300, -1, -1, -1, -1, -1, -1]).slice(0, aj.tof),
          br = mm.map((x) => (x > 0 ? x + 10 : x));
    const agora = Date.now();
    if (!aj.leve || agora - ultD >= 100) {
      ultD = agora;
      manda(`D,${mm.join(",")},${br.join(",")},1,150,300,2,3,290,80,3,1,${servidor.estado},31,${ms},20,90,100,2,150,0`);
    }
    if (!aj.leve || agora - ultQA >= 250) {
      ultQA = agora;
      manda(rz ? `Q,0,0,${sorteia(80, 3300)},${sorteia(80, 3300)},${sorteia(80, 3300)},${sorteia(80, 3300)}` : "Q,0,0,3000,3000,3000,3000");
      // cfg.rastreio imita a DIP 4 do rastreio ligada, com 2 ataques cortados; cfg.semRastreio, o firmware de antes de 17/11
      const fa = servidor.cfg, rt = fa.rastreio ? 1 : 0;
      // entradas: a chave física como chega nos pinos (servidor.entradas, bit 0 GPIO 12 ... bit 3 GPIO 15), para a calibração
      manda(`A,0,0,${rt ? 8 : 0},1,1,${rz ? sorteia(-350, 350) : 0},${rz ? sorteia(-350, 350) : 0},${rz ? sorteia(3, 180) : 20},${rz ? sorteia(-900, 900) : 0},0,${rz ? sorteia(0, 120) : 0},0,0,${rz ? sorteia(0, 45) : 0}${fa.semRastreio ? "" : `,${rt},${rt ? 2 : 0}${fa.semFios ? "" : "," + servidor.entradas + "," + aj.dip}`}`);
    }
    if (agora - ultM >= (aj.leve ? 500 : 250)) { ultM = agora; manda("M,4,2,100,100,01234567"); }    // mapa de probabilidade: 4 Hz no completo, 2 Hz no leve
    if (pista) manda(janela());
    if (alinha) {
      const dt = Date.now() - alinha.t0;
      if (dt >= alinha.fim) { manda("# alinha: tempo esgotado"); manda("Z,0,0,0," + alinha.pulsos + (servidor.cfg.zAntigo ? "" : ",0,0")); alinha = null; }
      else if (Date.now() - tZ >= 100) {
        tZ = Date.now();
        const fase = dt < 300 ? 1 : dt < 700 ? 2 : 3, erro = fase === 1 ? 0 : fase === 2 ? 125 - Math.round((dt - 300) * 0.25) : 12;
        alinha.pulsos = Math.floor(dt / 160);
        // giro desde o rumo inicial em décimos de grau (o oponente fica a 12,5 graus) e o limite de cada lado; firmware antigo manda só 4 campos
        const giro = fase === 1 ? 0 : fase === 2 ? Math.round(Math.min(125, (dt - 300) * 0.3125)) : 125;
        manda(`Z,${fase},${erro},${Math.max(0, Math.ceil((alinha.fim - dt) / 1000))},${alinha.pulsos}` + (servidor.cfg.zAntigo ? "" : `,${giro},90`));
      }
    }
  };

  // o robô grava a quantidade de ToF, avisa e reinicia: o fluxo cai e o painel (EventSource) volta a conectar e pede o cabeçalho (s1)
  const reiniciaRobo = (tof, toft = 0) => {
    manda("# tof gravado: o robo reinicia em 1 s para configurar os sensores");
    setTimeout(() => { aj.tof = tof; aj.toft = toft; streamLigado = false; servidor.reinicios++; servidor.derrubaFluxos(); }, 300);
  };
  const tofNome = () => (aj.tof === 5 && aj.toft ? "5t" : String(aj.tof));
  const srv = http.createServer((req, res) => {
    const u = new URL(req.url, "http://x");
    if (req.method === "OPTIONS") { res.writeHead(204, {...cors, "Access-Control-Allow-Methods": "GET, OPTIONS", "Access-Control-Allow-Headers": "*"}); res.end(); return; }
    if (u.pathname === "/controle") {
      res.writeHead(200, {"Content-Type": "text/html; charset=utf-8", "Cache-Control": "no-cache"}); res.end(fs.readFileSync(PAGINA_CONTROLE)); return;
    }
    if (servidor.mudo && (u.pathname === "/ping" || u.pathname === "/cmd")) { servidor.segurados.push(res); return; }   // robô sem resposta
    if (u.pathname === "/ping") { servidor.pings++; res.writeHead(200, {...cors, "Content-Type": "text/plain"}); res.end(u.searchParams.get("r") === "1" ? `pong ${servidor.rssi}` : "pong"); return; }
    if (u.pathname === "/cmd") {
      const c = u.searchParams.get("c") ?? "";
      recebidos.push(c);
      if (c === "go" && servidor.estado === 0) { servidor.estado = 1; manda("# largada pelo comando go: contagem de 5 s"); }
      if (c === "stop") servidor.estado = 0;
      const wa = /^wifi alcance ([01])$/.exec(c);
      if (wa) { servidor.u.alcance = +wa[1]; servidor.tSemControle = 0; manda(`# WiFi: alcance ${wa[1] === "1" ? "MAIOR, 15 dBm" : "normal, 8,5 dBm"}`); }
      const mb = /^manobra borda(?: ([ed]))?$/.exec(c);
      if (mb) manda(servidor.estado ? "! manobra so funciona com o robo parado (ESPERA)" : `# manobra de borda: re e giro de 135 graus para a ${mb[1] === "d" ? "direita" : "esquerda"}`);
      if (c === "s1") { streamLigado = true; cabecalho(servidor.cfg); }
      if (c === "s0") streamLigado = false;
      const al = /^alinha on(?: (\d+))?$/.exec(c);
      if (al) {
        if (servidor.estado !== 0) manda("! alinha so funciona com o robo parado (ESPERA)");
        else { const s = +(al[1] || 60); alinha = {t0: Date.now(), fim: s * 1000, pulsos: 0}; manda(`# alinha: ligado por ${s} s (so gira no lugar, nao anda, linha ignorada, so acompanha o oponente da frente, no maximo 90 graus de cada lado); alinha off para parar`); }
      }
      if (c === "alinha off" && alinha) { alinha = null; manda("# alinha: desligado"); manda("Z,0,0,0,0" + (servidor.cfg.zAntigo ? "" : ",0,0")); }
      if (c === "stop" || c === "go") { if (alinha) { alinha = null; manda("Z,0,0,0,0" + (servidor.cfg.zAntigo ? "" : ",0,0")); } }
      const ajc = /^ajuste(?: (\w+)(?: (\w+))?)?$/.exec(c);
      if (ajc) {
        const mostra = () => manda(`# ajustes (gravados no robo): auto ${aj.auto} | linha ${aj.linha} | tof ${tofNome()} | alinha ${aj.alinha} | wifi ${aj.wifi} | leve ${aj.leve}`);
        if (!ajc[1]) mostra();
        else if (servidor.estado !== 0) manda("! pare o robo antes (stop): as opcoes so mudam em ESPERA");
        else if (ajc[1] === "padrao") {
          const reinicia = tofNome() !== "5";
          Object.assign(aj, {auto: 0, linha: 0, alinha: 0, wifi: 0, leve: 0, dip: -1});
          manda("# ajustes: valores de fabrica");
          if (reinicia) reiniciaRobo(5); else { mostra(); cabecalho(servidor.cfg); }
        } else if (ajc[1] === "dipmap") {                 // fios da chave: 4 dígitos de 1 a 4, sem repetir; volta à chave física
          if (!/^[1-4]{4}$/.test(ajc[2] || "") || new Set(ajc[2]).size !== 4)
            manda("! uso: ajuste auto|linha|alinha|wifi|leve 0|1 | ajuste tof 5|5t|7 | ajuste dip 0-15|chave | ajuste dipmap 1234 | ajuste padrao | ajuste (mostra)");
          else { aj.dipmap = ajc[2]; aj.dip = -1; mostra(); cabecalho(servidor.cfg); }
        } else if (ajc[1] === "dip") {                    // chave DIP virtual: 0 a 15 ou "chave" (volta à física), como o debug.cpp
          const v = ajc[2] === "chave" ? -1 : /^\d+$/.test(ajc[2] || "") && +ajc[2] <= 15 ? +ajc[2] : null;
          if (v === null) manda("! uso: ajuste auto|linha|alinha|wifi|leve 0|1 | ajuste tof 5|5t|7 | ajuste dip 0-15|chave | ajuste padrao | ajuste (mostra)");
          else { aj.dip = v; mostra(); cabecalho(servidor.cfg); }
        } else if (!(ajc[1] in aj) || ajc[1] === "toft" || ajc[2] === undefined
                   || (ajc[1] === "tof" ? !["5", "5t", "7"].includes(ajc[2]) : !["0", "1"].includes(ajc[2]))) {
          manda("! uso: ajuste auto|linha|alinha|wifi|leve 0|1 | ajuste tof 5|5t|7 | ajuste padrao | ajuste (mostra)");
        } else if (ajc[1] === "tof" && ajc[2] !== tofNome()) reiniciaRobo(ajc[2] === "7" ? 7 : 5, ajc[2] === "5t" ? 1 : 0);
        else if (ajc[1] === "tof") { mostra(); cabecalho(servidor.cfg); }
        else { aj[ajc[1]] = +ajc[2]; if (ajc[1] === "auto") manda(+ajc[2] ? "# modo autonomo gravado: vale quando o robo for ligado de novo (para largar agora, use go)" : "# modo autonomo desligado: o robo fica em ESPERA ate mandarem"); mostra(); cabecalho(servidor.cfg); }
      }
      // calibração dos ToF no dojô: responde como o debug.cpp, uns 300 ms depois (servidor.tcDemora); cfg.tcNaoVe = "FE" imita
      // o sensor que não vê. A linha T sai no começo e no fim de cada medida, como no firmware
      const tc = /^tofcal (vazio|perto|longe)(?: (\w+))?$/i.exec(c);
      if (tc) {
        const n = (tc[2] || "").toUpperCase(), k = tcNomes().indexOf(n), est = servidor.tc;
        if (servidor.estado !== 0) manda("! pare o robo antes (stop): os ToF so sao calibrados parados");
        else if (n && k < 0) manda(`! tofcal: sensor ${n} nao esta em uso`);
        else if (est.med) manda("! espere a medida em curso terminar");
        else {
          est.med = tc[1] === "vazio" ? 1 : tc[1] === "perto" ? 2 : 3; est.mi = n ? k : -1;
          manda(`# tofcal ${tc[1]}${n ? " " + n : ""}: medindo`); linhaT();
          setTimeout(() => {
            est.med = 0; est.mi = -1;
            if (tc[1] === "vazio") {
              tcNomes().forEach((m, j) => { if (!n || j === k) est.p[j] |= 1; });
              manda(n ? `# tofcal vazio ${n}: ok (agora: tofcal perto ${n} e tofcal longe ${n})` : "# tofcal vazio: ok (agora, sensor por sensor: tofcal perto NOME e tofcal longe NOME)");
            }
            else if (servidor.cfg.tcNaoVe === n) manda(`! tofcal ${tc[1]} ${n}: o ${n} nao viu o adversario (3 leituras na janela); confira a posicao e repita`);
            else if (tc[1] === "perto") { est.p[k] |= 2; manda(`# tofcal perto ${n}: ok, le 51 mm (esperado 50), sinal 18.20 MCPS`); }
            else {
              est.p[k] |= 4; servidor.tcAlvo[n] = 480;
              manda(`# tofcal longe ${n}: ok, le 166 mm (esperado 165), sinal 4.10 MCPS, ruido 0.40 MCPS -> exige 0.50 MCPS (sinal minimo mantido); ve este adversario ate ~480 mm (alcance do sensor 516)`);
              if (servidor.cfg.tcAviso) manda(`! tofcal longe ${n}: a distancia lida difere da esperada em mais de 15%: confira se o robo esta no centro e o adversario no lugar`);
            }
            cabecalho(servidor.cfg);
          }, servidor.tcDemora);
        }
      }
      const tcr = /^tofcal recomeca(?: (\w+))?$/i.exec(c);
      if (tcr) {
        const n = (tcr[1] || "").toUpperCase(), k = tcNomes().indexOf(n), est = servidor.tc;
        if (n && k < 0) manda(`! tofcal: sensor ${n} nao esta em uso`);
        else if (est.med) manda("! espere a medida em curso terminar");
        else { est.alvo = n ? k : -1; est.p = est.p.map((q, j) => !n || j === k ? 0 : q); manda(`# tofcal: rodada nova ${n ? "so do " + n : "de todos os sensores"}`); linhaT(); }
      }
      const tcp = /^tofcal pula (\w+)(?: (vazio|perto|longe))?$/i.exec(c);
      if (tcp) {
        const k = tcNomes().indexOf(tcp[1].toUpperCase()), bits = !tcp[2] ? 16 | 32 : {vazio: 8, perto: 16, longe: 32}[tcp[2]];
        if (k < 0) manda(`! tofcal: sensor ${tcp[1]} nao esta em uso`);
        else { servidor.tc.p[k] |= bits; manda(`# tofcal: ${tcp[2] || ""} ${tcp[1]} pulado nesta rodada`); linhaT(); }
      }
      if (c === "calpista on") { pista = true; manda("# calpista ON: linhas J com minimo, maximo e media de cada sensor de borda"); }
      if (c === "calpista off") { pista = false; manda("# calpista OFF"); }
      const bl = /^bordalim (\w+) (\d+)(?: (\d+) (\d+))?$/.exec(c);
      if (bl) {
        const i = nomes.indexOf(bl[1].toUpperCase());
        if (i >= 0) {
          const lim = +bl[2], p = bl[3] ? +bl[3] : lim * 3, b = bl[4] ? +bl[4] : Math.round(lim / 3);
          Object.assign(bordas[i], {lim, preto: p, branco: b, grav: 1, pista: 1});
          manda(`# ${bl[1]}: limiar de pista ${lim} mV gravado (preto ${p}, branco ${b})`);
          cabecalho(servidor.cfg);
        }
      }
      res.writeHead(200, {...cors, "Content-Type": "text/plain"}); res.end(u.searchParams.get("r") === "1" ? `ok ${servidor.rssi}` : "ok"); return;
    }
    if (u.pathname === "/stream") {
      res.writeHead(200, {...cors, "Content-Type": "text/event-stream", Connection: "keep-alive"});
      res.write("retry: 1000\n\n");
      fluxos.set(res, u.searchParams.get("c") === "1");
      if (u.searchParams.get("c") === "1") servidor.aberturasControle++;
      req.on("close", () => fluxos.delete(res));
      return;
    }
    res.writeHead(404, cors); res.end("nao existe");
  });
  const servidor = {
    recebidos, cfg: {}, srv, bordas, estado: 0, aj, entradas: 0, reinicios: 0, tcAlvo: {}, perdeCab: 0,
    tc: {alvo: -1, med: 0, mi: -1, p: []}, tcDemora: 300,
    cena: {faixa: []},
    perfil: {pretoMv: 2800, brancoMv: 300, ruidoMv: 40, arranhaoProb: 0, arranhaoMv: 1700, sujeiraProb: 0, sujeiraMv: 900, invertido: false, digital: false},
    pistaLigada: () => pista,
    derrubaFluxos() { for (const r of fluxos.keys()) r.destroy(); fluxos.clear(); },
    controles: () => [...fluxos.values()].filter(Boolean).length,
    // linha U do controle remoto: o que o robô de mentira "vê" (vias: a chave física; aj.dip passa por cima)
    u: {vias: 1, f1: 1, visto: 0, ang: 0, dist: -1, borda: 0, v: 0, w: 0, teste: 0, alcance: 0,
        sens: [[90, -1], [20, -1], [0, -1], [-20, -1], [-90, -1], [160, -1], [-160, -1]]},
    rssi: -58, mudo: false, segurados: [], pings: 0, congelaU: false, aberturasControle: 0, tSemControle: 0,
    solta() { servidor.mudo = false; for (const r of servidor.segurados) { try { r.writeHead(200, cors); r.end(`ok ${servidor.rssi}`); } catch (e) {} } servidor.segurados = []; },
    fluxosAbertos: () => fluxos.size,
    manda,
    porta: () => srv.address().port,
    fecha() { clearInterval(timer); servidor.derrubaFluxos(); srv.close(); srv.closeAllConnections?.(); },
  };
  timer = setInterval(() => { if (streamLigado && fluxos.size) quadro(); }, 20);
  const linhaU = () => {
    const x = servidor.u, b = aj.dip >= 0 ? aj.dip : x.vias, f1 = x.f1 !== 0;
    const estr = b & 1 ? 0 : b & 2 ? 1 : b & 4 ? 2 : 0, rast = f1 && (b & 8) ? 1 : 0, esc = f1 ? (b === 0 || b === 15 ? 1 : 0) : (b & 8 ? 1 : 0);
    // como no debug.cpp desde 02/12: alcance, quantidade de ToF e o ângulo e a medida de cada um (radar)
    mandaControle(`U,${servidor.estado},${estr},${esc},${rast},${aj.dip},${x.teste},${x.visto},${x.ang},${x.dist},${x.borda},${x.v},${x.w},0,${b},${x.f1},` +
                  `${x.alcance},${x.sens.length},${x.sens.map((s) => s.join(",")).join(",")}`);
  };
  // 10 linhas U por segundo; congelaU imita uma conexão presa (o fluxo aberto sem mandar nada). Como o telemetria.cpp, o
  // alcance maior volta ao normal sozinho depois de 8 s sem nenhuma página do controle conectada
  const timerU = setInterval(() => {
    if (servidor.controles()) { servidor.tSemControle = 0; if (!servidor.congelaU) linhaU(); }
    else if (servidor.u.alcance) {
      if (!servidor.tSemControle) servidor.tSemControle = Date.now();
      else if (Date.now() - servidor.tSemControle >= 8000) { servidor.u.alcance = 0; servidor.tSemControle = 0; }
    }
  }, 100);
  const fechaAntes = servidor.fecha;
  servidor.fecha = () => { clearInterval(timerU); fechaAntes(); };
  return new Promise((ok) => srv.listen(porta, "127.0.0.1", () => ok(servidor)));
}
