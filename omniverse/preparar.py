#!/usr/bin/env python3
"""Prepara tudo num PC novo (Windows, Linux ou Mac): dependencias, compilacao do simulador e uma luta de teste.

  python preparar.py          # depois: python gera_lutas.py --nivel padrao
Precisa de Python 3.10+ e de internet (pip). Nao precisa de GPU: a GPU so entra em run_in_isaac.py.
"""
import os
import shutil
import subprocess
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
EXE = ".exe" if os.name == "nt" else ""


def passo(txt):
    print(f"\n== {txt}", flush=True)


def main():
    if sys.version_info < (3, 10):
        sys.exit("Precisa de Python 3.10 ou mais novo.")
    passo("dependencias (numpy, trimesh, usd-core" + ("" if shutil.which("g++") else ", ziglang") + ")")
    pacotes = ["numpy", "trimesh", "usd-core"] + ([] if shutil.which("g++") else ["ziglang==0.14.0"])
    subprocess.run([sys.executable, "-m", "pip", "install", "--quiet"] + pacotes, check=True)

    passo("compilando o simulador de combate com o firmware real (uns 2 minutos)")
    subprocess.run([sys.executable, os.path.join(AQUI, "compila_sim.py")], check=True)

    passo("luta de teste")
    exe = os.path.join(AQUI, "build", "combate_real" + EXE)
    r = subprocess.run([exe, "-s", "1", "-d", "1", "-c", "preto", "-t", "30"], capture_output=True, text=True, check=True)
    print(r.stdout.strip().splitlines()[-1])

    passo("USD de teste")
    saida = os.path.join(AQUI, "resultados", "teste")
    os.makedirs(saida, exist_ok=True)
    rastro = os.path.join(saida, "teste.json")
    subprocess.run([exe, "-s", "1", "-d", "1", "-c", "preto", "-t", "30", "-r", rastro], capture_output=True, check=True)
    subprocess.run([sys.executable, "-I", os.path.join(AQUI, "build_usd.py"), "--cad", os.path.join(os.path.dirname(AQUI), "cad", "stl"),
                    "--rastro", rastro, "--saida", os.path.join(saida, "teste.usda")], check=True)
    print("\nPronto. Proximos passos:\n  python gera_lutas.py --nivel rapido      (teste, poucos minutos)\n"
          "  python gera_lutas.py --nivel padrao      (bateria completa de chaves x adversarios)\n"
          "  python run_in_isaac.py --pasta resultados/usd   (no PC com RTX e Isaac Sim)")


if __name__ == "__main__":
    main()
