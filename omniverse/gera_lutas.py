#!/usr/bin/env python3
"""Roda a bateria (chave DIP do Grupo D x adversários x estratégia do adversário x sementes) com o firmware real.

  python gera_lutas.py --nivel rapido            # 4 adversários, 3 chaves: poucos minutos
  python gera_lutas.py --nivel padrao            # 17 adversários x 16 chaves x 3 estratégias x 5 sementes
  python gera_lutas.py --nivel completo          # 20 sementes
Opções: --dips 1,2,4  --adversarios pesado_1kg,preto_pla  --sementes 5  --tempo 90  --usd amostra|nenhum|todas
Saídas em resultados/: lutas.csv, resumo_dip.csv, resumo_adversario.csv, matriz_dip_adversario.csv, relatorio.md,
e (com --usd) usd/<nome>.usda para abrir no Isaac Sim.
"""
import argparse
import csv
import io
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import cenarios as C

AQUI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(AQUI)
EXE = ".exe" if os.name == "nt" else ""
CAMPOS = ["semente", "estr_a", "estr_b", "cor_b", "motor_b", "vencedor", "motivo", "tempo", "contato", "levantado_a",
          "levantado_b", "aquec_a", "aquec_b", "destravas_a", "destravas_b", "prim_contato", "f_max", "largada_a",
          "largada_b", "manobras_a", "manobras_b"]
DIP_B = {"rush": 1, "flank": 2, "fanout": 4}   # chave do adversário (via 4 desligada: sem rastreio)


def roda(exe, dip, nome_adv, estr_b, semente, tempo, rastro=None):
    a = C.ADVERSARIOS[nome_adv]
    cmd = [exe, "-s", str(semente), "-d", str(dip), "-D", str(DIP_B[estr_b]), "-t", str(tempo)] + C.opcoes(a)
    if rastro:
        cmd += ["-r", rastro]
    saida = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout.strip().splitlines()[-1]
    d = dict(zip(CAMPOS, next(csv.reader(io.StringIO(saida)))))
    d.update({"dip": dip, "adversario": nome_adv, "estr_b": estr_b, "semente": int(semente),
              "vencedor": int(d["vencedor"]), "motivo": int(d["motivo"]), "tempo": float(d["tempo"])})
    return d


def resumo(lutas):
    n = len(lutas)
    v = sum(d["vencedor"] == 0 for d in lutas)
    de = sum(d["vencedor"] == 1 for d in lutas)
    e = sum(d["vencedor"] == -1 for d in lutas)
    caiu = sum(d["vencedor"] == 1 and d["motivo"] == 2 for d in lutas)
    tv = [d["tempo"] for d in lutas if d["vencedor"] == 0]
    return {"lutas": n, "vitorias": v, "derrotas": de, "empates": e, "caiu_sozinho": caiu,
            "pct_vitoria": round(100 * v / n, 1) if n else 0, "tempo_medio_vitoria": round(sum(tv) / len(tv), 2) if tv else ""}


def grava(caminho, linhas, campos):
    with open(caminho, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=campos, extrasaction="ignore")
        w.writeheader()
        w.writerows(linhas)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--nivel", choices=list(C.NIVEIS), default="padrao")
    ap.add_argument("--dips")
    ap.add_argument("--adversarios")
    ap.add_argument("--estr-adv")
    ap.add_argument("--sementes", type=int)
    ap.add_argument("--tempo", type=int, default=90)
    ap.add_argument("--usd", choices=["nenhum", "amostra", "todas"], default="amostra")
    ap.add_argument("--exe", default=os.path.join(AQUI, "build", "combate_real" + EXE))
    ap.add_argument("--saida", default=os.path.join(AQUI, "resultados"))
    a = ap.parse_args()
    if not os.path.exists(a.exe):
        sys.exit(f"Nao achei {a.exe}. Rode antes: python preparar.py")

    dips, advs, estrs, nsem = C.NIVEIS[a.nivel]
    dips = [int(x) for x in a.dips.split(",")] if a.dips else dips
    advs = a.adversarios.split(",") if a.adversarios else advs
    estrs = a.estr_adv.split(",") if a.estr_adv else estrs
    nsem = a.sementes or nsem
    os.makedirs(a.saida, exist_ok=True)
    tarefas = [(d, ad, eb, s) for d in dips for ad in advs for eb in estrs for s in range(1, nsem + 1)]
    print(f"{len(tarefas)} lutas ({len(dips)} chaves x {len(advs)} adversarios x {len(estrs)} estrategias x {nsem} sementes)")

    with ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
        lutas = []
        for i, r in enumerate(ex.map(lambda t: roda(a.exe, t[0], t[1], t[2], t[3], a.tempo), tarefas), 1):
            lutas.append(r)
            if i % 200 == 0:
                print(f"  {i}/{len(tarefas)}", flush=True)

    grava(os.path.join(a.saida, "lutas.csv"), lutas, ["dip", "adversario", "estr_b", "semente"] + CAMPOS[1:])
    por_dip, por_adv, matriz = {}, {}, {}
    for d in lutas:
        por_dip.setdefault(d["dip"], []).append(d)
        por_adv.setdefault(d["adversario"], []).append(d)
        matriz.setdefault((d["dip"], d["adversario"]), []).append(d)
    campos_r = ["lutas", "vitorias", "derrotas", "empates", "caiu_sozinho", "pct_vitoria", "tempo_medio_vitoria"]
    rd = [{"dip": k, **C.decodifica_dip(k), **resumo(v)} for k, v in sorted(por_dip.items())]
    ra = [{"adversario": k, **{x: C.ADVERSARIOS[k][x] for x in ("cor", "material", "motor", "massa", "bandeira")}, **resumo(v)}
          for k, v in por_adv.items()]
    rm = [{"dip": k[0], "adversario": k[1], **resumo(v)} for k, v in sorted(matriz.items())]
    grava(os.path.join(a.saida, "resumo_dip.csv"), rd, ["dip", "descricao"] + campos_r)
    grava(os.path.join(a.saida, "resumo_adversario.csv"), ra, ["adversario", "cor", "material", "motor", "massa", "bandeira"] + campos_r)
    grava(os.path.join(a.saida, "matriz_dip_adversario.csv"), rm, ["dip", "adversario"] + campos_r)
    relatorio(a.saida, rd, ra, rm, dips, advs, len(lutas), nsem, estrs)

    if a.usd != "nenhum":
        gera_usd(a, dips, advs, estrs, lutas)


def relatorio(saida, rd, ra, rm, dips, advs, n, nsem, estrs):
    L = ["# Resultado da bateria", "",
         f"{n} lutas, {nsem} semente(s) por combinacao, adversario com estrategia {', '.join(estrs)}. Fisica a mao do simulador do grupo: "
         "serve para comparar chaves e adversarios, nao para prever o dojo real.", "",
         "## Por chave DIP do Grupo D", "", "| DIP | descricao | lutas | vence | % | cai so | empata |", "|---|---|---|---|---|---|---|"]
    for r in sorted(rd, key=lambda r: -r["pct_vitoria"]):
        L.append(f"| {r['dip']} | {r['descricao']} | {r['lutas']} | {r['vitorias']} | {r['pct_vitoria']} | {r['caiu_sozinho']} | {r['empates']} |")
    L += ["", "## Por adversario (todas as chaves)", "", "| adversario | cor | material | rpm | kg | bandeira mm | % vitoria |", "|---|---|---|---|---|---|---|"]
    for r in sorted(ra, key=lambda r: r["pct_vitoria"]):
        L.append(f"| {r['adversario']} | {r['cor']} | {r['material']} | {r['motor']} | {r['massa']} | {r['bandeira']} | {r['pct_vitoria']} |")
    L += ["", "## % de vitoria: chave x adversario", ""]
    L.append("| DIP | " + " | ".join(advs) + " |")
    L.append("|---|" + "---|" * len(advs))
    idx = {(r["dip"], r["adversario"]): r["pct_vitoria"] for r in rm}
    for d in dips:
        L.append(f"| {d} ({C.decodifica_dip(d)['dip']}) | " + " | ".join(str(idx.get((d, ad), "")) for ad in advs) + " |")
    open(os.path.join(saida, "relatorio.md"), "w", encoding="utf-8").write("\n".join(L) + "\n")
    print("relatorio:", os.path.join(saida, "relatorio.md"))


def gera_usd(a, dips, advs, estrs, lutas):
    """uma luta por (chave x adversario) na amostra; todas as lutas com --usd todas."""
    pasta = os.path.join(a.saida, "usd")
    os.makedirs(pasta, exist_ok=True)
    if a.usd == "todas":
        escolhidas = lutas
    else:
        escolhidas = [d for d in lutas if d["semente"] == 1 and d["estr_b"] == estrs[0]
                      and (len(dips) <= 6 or d["dip"] in C.DIP_BASICAS)]
    cad = os.path.join(REPO, "cad", "stl")
    ok = 0
    for d in escolhidas:
        nome = f"dip{d['dip']:02d}_{d['adversario']}_vs-{d['estr_b']}_s{d['semente']}"
        rastro = os.path.join(pasta, nome + ".json")
        roda(a.exe, d["dip"], d["adversario"], d["estr_b"], d["semente"], a.tempo, rastro)
        subprocess.run([sys.executable, "-I", os.path.join(AQUI, "build_usd.py"), "--cad", cad, "--rastro", rastro,
                        "--saida", os.path.join(pasta, nome + ".usda"), "--assets", os.path.join(pasta, "assets")],
                       check=True, stdout=subprocess.DEVNULL)
        os.remove(rastro)
        ok += 1
    print(f"{ok} USD em {pasta}")


if __name__ == "__main__":
    main()
