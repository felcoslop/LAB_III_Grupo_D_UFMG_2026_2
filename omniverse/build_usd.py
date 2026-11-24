#!/usr/bin/env python3
"""Gera a cena USD do robô sumô (CAD do repositório) e anima uma luta simulada.

Uso:
  python build_usd.py --cad ../cad/stl --rastro rastro.json --saida luta.usda [--assets pasta]

Convenções (README do repositório, seção CAD):
  CAD -> robô (mm):  x_robo = 51 - x,  y_robo = -y,  z_robo = z + 3
  Origem do robô: meio do eixo das rodas, no chão; x para a frente, y para a esquerda; z para cima.
  Cena em metros, Z para cima, dojô com centro na origem (como o rastro do simulador).
Rastro (um quadro a cada 20 ms), por robô: ex, ey, th, angE, angD, arfagem, rolagem, fora, estado, opVisto.
"""
import argparse
import json
import math
import os

import numpy as np
import trimesh
from pxr import Gf, Sdf, Usd, UsdGeom, UsdLux, UsdPhysics, Vt

# peças do robô montado (as de referência de eletrônica ficam de fora: 110 mil triângulos sem ganho visual)
PECAS = {
    "chassi_LAB3_B": ("LAB3-B.stl", (0.85, 0.85, 0.80)),
    "topo": ("Topo.stl", (0.85, 0.85, 0.80)),
    "haste_L": ("Haste_L.stl", (0.85, 0.85, 0.80)),
    "haste_R": ("Haste_R.stl", (0.85, 0.85, 0.80)),
    "suporte_L": ("Suporte_L.stl", (0.30, 0.30, 0.32)),
    "suporte_R": ("Suporte_R.stl", (0.30, 0.30, 0.32)),
    "roda_motor_D": ("Roda_Motor_D.stl", (0.95, 0.80, 0.10)),
    "roda_motor_L": ("Roda_Motor_L.stl", (0.95, 0.80, 0.10)),
    "linha_BFE": ("Linha_LF.stl", (0.10, 0.35, 0.10)),
    "linha_BFD": ("Linha_RF.stl", (0.10, 0.35, 0.10)),
    "linha_BTE": ("Linha_L.stl", (0.10, 0.35, 0.10)),
    "linha_BTD": ("Linha_R.stl", (0.10, 0.35, 0.10)),
}
# geometria do dojô (RoboCore 1 kg, como no config.h do firmware)
DOJO_D = 0.770
FAIXA = 0.025
ALTURA_DOJO = 0.050   # dojô real tem uns 5 cm de altura
SHIKIRI_C, SHIKIRI_L, SHIKIRI_AFAST = 0.100, 0.010, 0.100
Y_LADO, X_TRAS, X_FACE, X_PONTA = 0.0745, -0.031, 0.100, 0.118   # fisica.h do simulador


def cad_para_robo(v_mm):
    """vértices (N,3) em mm no referencial do CAD -> metros no referencial do robô."""
    p = np.asarray(v_mm, dtype=np.float64)
    out = np.empty_like(p)
    out[:, 0] = 51.0 - p[:, 0]
    out[:, 1] = -p[:, 1]
    out[:, 2] = p[:, 2] + 3.0
    return out / 1000.0


def malha_usd(stage, caminho, malha, cor):
    m = UsdGeom.Mesh.Define(stage, caminho)
    m.CreatePointsAttr(Vt.Vec3fArray.FromNumpy(malha.vertices.astype(np.float32)))
    m.CreateFaceVertexCountsAttr(Vt.IntArray.FromNumpy(np.full(len(malha.faces), 3, dtype=np.int32)))
    m.CreateFaceVertexIndicesAttr(Vt.IntArray.FromNumpy(malha.faces.reshape(-1).astype(np.int32)))
    m.CreateSubdivisionSchemeAttr("none")
    m.CreateDoubleSidedAttr(True)
    m.CreateDisplayColorAttr([Gf.Vec3f(*cor)])
    return m


def cilindro(stage, caminho, raio, altura, z0, cor):
    c = UsdGeom.Cylinder.Define(stage, caminho)
    c.CreateRadiusAttr(raio)
    c.CreateHeightAttr(altura)
    c.CreateAxisAttr("Z")
    UsdGeom.XformCommonAPI(c).SetTranslate(Gf.Vec3d(0, 0, z0 + altura / 2))
    c.CreateDisplayColorAttr([Gf.Vec3f(*cor)])
    return c


def monta_dojo(stage, raiz="/Mundo/Dojo"):
    UsdGeom.Xform.Define(stage, raiz)
    cilindro(stage, f"{raiz}/borda_branca", DOJO_D / 2, ALTURA_DOJO, 0.0, (0.95, 0.95, 0.95))
    cilindro(stage, f"{raiz}/piso_preto", DOJO_D / 2 - FAIXA, ALTURA_DOJO + 0.0005, 0.0, (0.03, 0.03, 0.03))
    # a face de cima fica em z = ALTURA_DOJO; o robô anda sobre ela
    for i, lado in enumerate((-1, 1)):
        s = UsdGeom.Cube.Define(stage, f"{raiz}/shikiri_{i}")
        s.CreateSizeAttr(1.0)
        xf = UsdGeom.XformCommonAPI(s)
        xf.SetTranslate(Gf.Vec3d(0, lado * (SHIKIRI_AFAST / 2 + SHIKIRI_L / 2 + 0.0), ALTURA_DOJO + 0.0006))
        xf.SetScale(Gf.Vec3f(SHIKIRI_L, SHIKIRI_C, 0.0004))
        s.CreateDisplayColorAttr([Gf.Vec3f(0.9, 0.35, 0.1)])
    # colisão do piso para uma versão física (o replay é cinemático e ignora isso)
    UsdPhysics.CollisionAPI.Apply(stage.GetPrimAtPath(f"{raiz}/piso_preto"))


def asset_robo(pasta_assets, pasta_cad, cor_chassi):
    """grava (uma vez por cor) o robô do CAD num arquivo .usd e devolve o caminho. As lutas só o referenciam."""
    os.makedirs(pasta_assets, exist_ok=True)
    nome = "robo_%02x%02x%02x.usdc" % tuple(int(round(c * 255)) for c in cor_chassi)
    caminho = os.path.join(pasta_assets, nome)
    if os.path.exists(caminho):
        return caminho
    st = Usd.Stage.CreateNew(caminho)
    UsdGeom.SetStageUpAxis(st, UsdGeom.Tokens.z)
    UsdGeom.SetStageMetersPerUnit(st, 1.0)
    monta_robo(st, "/Robo", pasta_cad, cor_chassi=cor_chassi)
    st.SetDefaultPrim(st.GetPrimAtPath("/Robo"))
    st.GetRootLayer().Save()
    return caminho


def usa_asset(stage, caminho, arq_asset):
    UsdGeom.Xform.Define(stage, caminho)
    rel = os.path.relpath(arq_asset, os.path.dirname(stage.GetRootLayer().realPath)).replace("\\", "/")
    stage.GetPrimAtPath(caminho).GetReferences().AddReference("./" + rel)


def caixa(stage, caminho, x0, x1, y0, y1, z0, z1, cor):
    """caixa fina no referencial do robô (metros), para bandeiras e chapa."""
    c = UsdGeom.Cube.Define(stage, caminho)
    c.CreateSizeAttr(1.0)
    xf = UsdGeom.XformCommonAPI(c)
    xf.SetTranslate(Gf.Vec3d((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    xf.SetScale(Gf.Vec3f(x1 - x0, y1 - y0, z1 - z0))
    c.CreateDisplayColorAttr([Gf.Vec3f(*cor)])
    return c


def monta_robo(stage, caminho, pasta_cad, cor_chassi=None):
    """cria um Xform com as peças do CAD já no referencial do robô. Devolve o Xform."""
    UsdGeom.Xform.Define(stage, caminho)
    cache = {}
    for nome, (arq, cor) in PECAS.items():
        if arq not in cache:
            t = trimesh.load(os.path.join(pasta_cad, arq), force="mesh")
            t.merge_vertices()
            t.vertices = cad_para_robo(t.vertices)
            # a conversão x -> 51 - x e y -> -y tem determinante +1 (dois espelhos), então a orientação das faces se mantém
            cache[arq] = t
        malha_usd(stage, f"{caminho}/{nome}", cache[arq], cor_chassi if (cor_chassi and nome.startswith(("chassi", "topo", "haste"))) else cor)
    return UsdGeom.Xform(stage.GetPrimAtPath(caminho))


def anima(stage, caminho, quadros, k, fps):
    """k = 0 (Grupo D) ou 1 (adversário). Campos por robô começam em 1 + 10 k."""
    x = UsdGeom.Xform(stage.GetPrimAtPath(caminho))
    t_op = x.AddTranslateOp()
    z_op = x.AddRotateZOp()
    y_op = x.AddRotateYOp()
    x_op = x.AddRotateXOp()
    o = 1 + 10 * k
    for q in quadros:
        tc = round(q[0] * fps)
        ex, ey, th, _, _, arf, rol, fora = q[o], q[o + 1], q[o + 2], q[o + 3], q[o + 4], q[o + 5], q[o + 6], q[o + 7]
        queda = 0.0
        t_op.Set(Gf.Vec3d(ex, ey, ALTURA_DOJO), tc)
        z_op.Set(math.degrees(th), tc)
        y_op.Set(-math.degrees(arf), tc)   # arfagem positiva = nariz para cima
        x_op.Set(math.degrees(rol), tc)    # rolagem positiva = lado esquerdo para cima


COR_MDF = (0.76, 0.60, 0.42)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cad", required=True)
    ap.add_argument("--rastro", required=True)
    ap.add_argument("--saida", required=True)
    ap.add_argument("--assets", default=None, help="pasta dos robôs compartilhados (padrão: <saida>/../assets)")
    ap.add_argument("--cor-adversario", choices=["preto", "branco", "mdf"], default=None, help="força a cor (padrão: a do rastro)")
    a = ap.parse_args()

    d = json.load(open(a.rastro))
    quadros = d["quadros"]
    cfg = d.get("config", {})
    fps = 50  # um quadro a cada 20 ms
    cor_adv = a.cor_adversario or ("mdf" if abs(cfg.get("reflB", -1) - 0.45) < 0.01 else "branco" if cfg.get("brancoB") else "preto")
    cor_b = {"preto": (0.05, 0.05, 0.05), "branco": (0.95, 0.95, 0.95), "mdf": COR_MDF}[cor_adv]
    if cfg.get("materialB") == 1 and cor_adv != "mdf":
        pass  # a chapa de MDF fica na cor escolhida; a chapa em si entra como peça abaixo
    assets = a.assets or os.path.join(os.path.dirname(os.path.abspath(a.saida)), "assets")

    stage = Usd.Stage.CreateNew(a.saida)
    UsdGeom.SetStageUpAxis(stage, UsdGeom.Tokens.z)
    UsdGeom.SetStageMetersPerUnit(stage, 1.0)
    stage.SetTimeCodesPerSecond(fps)
    t0, t1 = round(quadros[0][0] * fps), round(quadros[-1][0] * fps)
    stage.SetStartTimeCode(t0)
    stage.SetEndTimeCode(t1)
    stage.SetFramesPerSecond(fps)
    UsdGeom.Xform.Define(stage, "/Mundo")
    stage.SetDefaultPrim(stage.GetPrimAtPath("/Mundo"))

    monta_dojo(stage)
    usa_asset(stage, "/Mundo/GrupoD", asset_robo(assets, a.cad, (0.85, 0.30, 0.10)))
    usa_asset(stage, "/Mundo/Adversario", asset_robo(assets, a.cad, cor_b))
    tlib = round(d.get("liberado", 5.0) * fps)
    # bandeiras laterais (abrem na largada) e chapa de MDF na frente
    for caminho, mm in (("/Mundo/GrupoD", cfg.get("bandeiraA", 0)), ("/Mundo/Adversario", cfg.get("bandeiraB", 0))):
        if mm > 0:
            for i, sg in enumerate((-1, 1)):
                y = sg * (Y_LADO + mm / 1000.0)
                c = caixa(stage, f"{caminho}/bandeira_{i}", X_TRAS, X_FACE, y - 0.0015, y + 0.0015, 0.0, 0.050,
                          (0.85, 0.30, 0.10) if caminho.endswith("GrupoD") else cor_b)
                vis = UsdGeom.Imageable(c).CreateVisibilityAttr()
                vis.Set(UsdGeom.Tokens.invisible, t0)
                vis.Set(UsdGeom.Tokens.inherited, tlib)
    if cfg.get("materialB") == 1:
        caixa(stage, "/Mundo/Adversario/chapa_mdf", X_PONTA - 0.004, X_PONTA, -Y_LADO, Y_LADO, 0.0005, 0.020, COR_MDF)
    anima(stage, "/Mundo/GrupoD", quadros, 0, fps)
    anima(stage, "/Mundo/Adversario", quadros, 1, fps)

    luz = UsdLux.DistantLight.Define(stage, "/Mundo/Sol")
    luz.CreateIntensityAttr(3000)
    UsdGeom.XformCommonAPI(luz).SetRotate(Gf.Vec3f(-55, 0, 35))
    dome = UsdLux.DomeLight.Define(stage, "/Mundo/Ambiente")
    dome.CreateIntensityAttr(400)

    cam = UsdGeom.Camera.Define(stage, "/Mundo/CameraTopo")
    cam.CreateFocalLengthAttr(24)
    UsdGeom.XformCommonAPI(cam).SetTranslate(Gf.Vec3d(0.0, -0.9, 0.9))
    UsdGeom.XformCommonAPI(cam).SetRotate(Gf.Vec3f(55, 0, 0))
    cam2 = UsdGeom.Camera.Define(stage, "/Mundo/CameraCima")
    cam2.CreateFocalLengthAttr(18)
    UsdGeom.XformCommonAPI(cam2).SetTranslate(Gf.Vec3d(0.0, 0.0, 1.2))

    stage.GetRootLayer().customLayerData = {
        "resultado": f"{d.get('motivo', '')}; vencedor={d.get('vencedor')}; tempo={d.get('tempo')}",
        "convencao": "CAD->robo: x=51-x, y=-y, z=z+3 (mm); metros; Z para cima",
        "config": json.dumps(cfg),
    }
    stage.GetRootLayer().Save()
    print("ok:", a.saida, "quadros:", len(quadros), "resultado:", d.get("motivo"))


if __name__ == "__main__":
    main()
