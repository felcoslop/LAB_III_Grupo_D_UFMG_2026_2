#!/usr/bin/env python3
"""Compila o simulador de combate (teste/combate) sem bash: g++ se existir, senão o zig do pip.

Gera dois executáveis em omniverse/build:
  combate_real    DIP4_FUNCAO=1 (firmware como ele roda no robô: DIP 4 = rastreio; 0000 e 1111 = perfil escuro)
  combate_perfil  DIP4_FUNCAO=0 (como a bateria oficial do grupo: DIP 4 = perfil escuro)
Mesmas fontes e flags do teste/combate/compila.sh.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

AQUI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(AQUI)
DIR = os.path.join(REPO, "teste", "combate")
MODULOS = "percepcao oponente rastreador borda estados cinematica motores telemetria arena chave antitrava".split()
COMUNS = ["fisica.cpp", "fisica_mujoco.cpp", "hal_combate.cpp", "combate.cpp", "main_nativo.cpp"]
EXE = ".exe" if os.name == "nt" else ""


def compilador():
    if shutil.which("g++"):
        return ["g++"]
    try:
        import ziglang  # noqa: F401
    except ImportError:
        sys.exit("Sem g++ e sem zig. Rode: python -m pip install ziglang==0.14.0")
    # zig no Windows não define M_PI sem isso
    return [sys.executable, "-m", "ziglang", "c++", "-D_USE_MATH_DEFINES", "-DM_PI=3.14159265358979323846"]


def compila(dip4, saida):
    cc = compilador()
    flags = ["-std=c++17", "-O2", "-DGEOMETRIA_BANCADA=0", "-DUSAR_MOTORES=1", "-DUSAR_WIFI=0", "-DQTD_TOF=7",
             f"-DDIP4_FUNCAO={dip4}", "-I", os.path.join(DIR, "stub"), "-I", os.path.join(REPO, "teste", "sim", "stub"),
             "-I", DIR, "-I", os.path.join(REPO, "firmware", "sumo_esp32"), "-Wno-unused-parameter", "-w"]
    with tempfile.TemporaryDirectory() as gen:
        fontes = [os.path.join(DIR, f) for f in COMUNS]
        for ns in ("fa", "fb"):
            for m in MODULOS:
                p = os.path.join(gen, f"{ns}_{m}.cpp")
                open(p, "w").write(f'#define FW_NS {ns}\n#define FW_ARQ "{m}.cpp"\n#include "fw_modulo.cpp"\n')
                fontes.append(p)
            p = os.path.join(gen, f"{ns}_ponte.cpp")
            api = "fw_api_a" if ns == "fa" else "fw_api_b"
            open(p, "w").write(f'#define FW_NS {ns}\n#define FW_API {api}\n#include "ponte_robo.cpp"\n')
            fontes.append(p)

        def um(f):
            o = os.path.join(gen, os.path.basename(f) + ".o")
            subprocess.run(cc + flags + ["-c", f, "-o", o], check=True)
            return o

        with ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
            objs = list(ex.map(um, fontes))
        subprocess.run(cc + objs + ["-o", saida], check=True)
    print("ok:", saida)


def main():
    out = os.path.join(AQUI, "build")
    os.makedirs(out, exist_ok=True)
    compila(1, os.path.join(out, "combate_real" + EXE))
    compila(0, os.path.join(out, "combate_perfil" + EXE))


if __name__ == "__main__":
    main()
