"""Abre as lutas animadas no Isaac Sim (Omniverse) e toca a linha do tempo.

NAO FOI TESTADO: o PC onde isto foi escrito nao tem GPU NVIDIA RTX. Rode no PC com RTX e Isaac Sim 4.5 ou 5.x:
  # instalacao por pip (Python 3.10 para o Isaac 4.5, 3.11 para o 5.x):
  #   pip install "isaacsim[all,extscache]" --extra-index-url https://pypi.nvidia.com
  python run_in_isaac.py --usd resultados/usd/dip01_preto_pla_vs-rush_s1.usda
  # instalacao pelo Omniverse Launcher / zip: troque "python" por ./python.sh (Linux) ou python.bat (Windows) da pasta do Isaac Sim
  python run_in_isaac.py --pasta resultados/usd              # toca todas as lutas da pasta, uma depois da outra
  python run_in_isaac.py --pasta resultados/usd --filtro bandeiras --headless --frames saida_frames
Se a janela abrir e as lutas nao tocarem, abra o .usda direto pela interface (File > Open) e aperte Play.

Os USD sao gerados por build_usd.py e usam so UsdGeom (o replay e cinematico: a fisica ja foi calculada
pelo simulador de combate com o firmware real).
"""
import argparse
import glob
import os

ap = argparse.ArgumentParser()
ap.add_argument("--usd", help="um arquivo .usda")
ap.add_argument("--pasta", help="pasta com varios .usda")
ap.add_argument("--filtro", default="", help="so os arquivos com este texto no nome")
ap.add_argument("--camera", default="/Mundo/CameraTopo", help="/Mundo/CameraTopo (inclinada) ou /Mundo/CameraCima")
ap.add_argument("--headless", action="store_true")
ap.add_argument("--frames", help="pasta onde salvar um PNG por quadro (opcional)")
ap.add_argument("--passo-frames", type=int, default=5, help="1 PNG a cada N quadros da luta (50 quadros/s)")
a = ap.parse_args()
if not (a.usd or a.pasta):
    ap.error("use --usd ou --pasta")
arquivos = [a.usd] if a.usd else sorted(glob.glob(os.path.join(a.pasta, "*.usda")))
arquivos = [os.path.abspath(f) for f in arquivos if a.filtro in os.path.basename(f)]

from isaacsim import SimulationApp  # noqa: E402  (precisa vir antes dos outros imports do Omniverse)

app = SimulationApp({"headless": a.headless, "renderer": "RaytracedLighting"})

import omni.timeline  # noqa: E402
import omni.usd  # noqa: E402

try:
    from omni.kit.viewport.utility import capture_viewport_to_file, get_active_viewport  # noqa: E402
except Exception:  # sem captura: so toca
    capture_viewport_to_file = get_active_viewport = None

tl = omni.timeline.get_timeline_interface()
for arq in arquivos:
    if not app.is_running():
        break
    print("luta:", os.path.basename(arq))
    omni.usd.get_context().open_stage(arq)
    for _ in range(30):
        app.update()
    stage = omni.usd.get_context().get_stage()
    vp = get_active_viewport() if get_active_viewport else None
    if vp is not None and stage.GetPrimAtPath(a.camera):
        vp.camera_path = a.camera
    tps = stage.GetTimeCodesPerSecond()
    t0, t1 = stage.GetStartTimeCode() / tps, stage.GetEndTimeCode() / tps
    tl.set_start_time(t0)
    tl.set_end_time(t1)
    tl.set_current_time(t0)
    tl.set_looping(False)
    tl.play()
    pasta_f = None
    if a.frames:
        pasta_f = os.path.join(a.frames, os.path.splitext(os.path.basename(arq))[0])
        os.makedirs(pasta_f, exist_ok=True)
    n = 0
    while app.is_running() and tl.get_current_time() < t1 - 1e-3:
        app.update()
        if pasta_f and capture_viewport_to_file and vp is not None and n % a.passo_frames == 0:
            capture_viewport_to_file(vp, os.path.join(pasta_f, f"{n:06d}.png"))
        n += 1
    tl.stop()

app.close()
