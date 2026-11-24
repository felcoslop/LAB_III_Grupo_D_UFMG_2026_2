"""Catálogo de chaves DIP e de adversários (regra RoboCore 1 kg: até 1 kg e 15,2 x 15,2 cm na largada).

Cada adversário vira opções do simulador de combate (teste/combate/main_nativo.cpp):
  -c cor (preto|branco|mdf)  -k material (pla|mdf)  -m rpm (1000|600|319)  -M massa (kg)  -f bandeiras (mm por lado)
"""


# ---- chave DIP do Grupo D (firmware v2.4.0, DIP4_FUNCAO 1): bit 0 = DIP 1 ... bit 3 = DIP 4
def decodifica_dip(bits):
    b = bits & 15
    estr = "rush" if b & 1 else "flank" if b & 2 else "fanout" if b & 4 else "rush"
    rastreio = bool(b & 8)
    escuro = b in (0, 15)
    conflito = bin(b & 7).count("1") > 1 and b != 15
    nome = f"{b:04b}"[::-1]          # DIP1 DIP2 DIP3 DIP4, como se lê na placa
    extra = (" +rastreio" if rastreio else "") + (" +escuro" if escuro else "") + (" (varias: vale a menor)" if conflito else "")
    return {"bits": b, "dip": nome, "estrategia": estr, "rastreio": rastreio, "escuro": escuro,
            "descricao": f"DIP {nome}: {estr}{extra}"}


TODAS_DIP = list(range(16))
DIP_BASICAS = [1, 2, 4, 9, 10, 12]      # rush, flank, fanout, e as três com rastreio
DIP_PURAS = [1, 2, 4]


# ---- adversários: nome -> opções
def adv(cor="preto", material="pla", motor=1000, massa=0.98, bandeira=0, nota=""):
    return {"cor": cor, "material": material, "motor": motor, "massa": massa, "bandeira": bandeira, "nota": nota}


ADVERSARIOS = {
    # cor (o ToF do Grupo D enxerga pior o preto: reflete 5% contra 60% do branco)
    "preto_pla":        adv("preto", nota="PLA preto, como o do Grupo D"),
    "branco_pla":       adv("branco", nota="PLA branco: reflete muito"),
    "mdf_cru":          adv("mdf", "mdf", nota="chapa de MDF sem pintura (refletância 0,45)"),
    "preto_mdf":        adv("preto", "mdf", nota="chapa de MDF pintada de preto"),
    "branco_mdf":       adv("branco", "mdf", nota="chapa de MDF pintada de branco"),
    # motores
    "rapido_1000rpm":   adv(motor=1000, nota="motorredutor 1000 rpm (muita velocidade, pouco torque)"),
    "medio_600rpm":     adv(motor=600),
    "lento_319rpm":     adv(motor=319, nota="mesmo motor do Grupo D"),
    # massa (limite RoboCore: 1 kg)
    "leve_600g":        adv(massa=0.60, nota="robô leve"),
    "pesado_1kg":       adv(massa=1.00, nota="no limite de 1 kg"),
    # bandeiras laterais abertas na largada (o robô cabe nos 15,2 cm fechado; confirmar no regulamento se pode abrir)
    "bandeiras_40_preto":  adv("preto", bandeira=40, nota="abas laterais de +4 cm por lado, pretas"),
    "bandeiras_40_branco": adv("branco", bandeira=40, nota="abas laterais brancas: refletem no ToF"),
    "bandeiras_70_mdf":    adv("mdf", "mdf", bandeira=70, nota="abas de MDF de +7 cm por lado"),
    # combinações duras
    "pesado_rapido_mdf":   adv("preto", "mdf", motor=1000, massa=1.0, nota="pior caso: 1 kg, MDF e 1000 rpm"),
    "leve_rapido_branco":  adv("branco", motor=1000, massa=0.60),
    "pesado_lento_bandeiras": adv("preto", motor=319, massa=1.0, bandeira=40),
    "leve_lento_branco":   adv("branco", motor=319, massa=0.60),
}

NIVEIS = {   # (dips, adversários, estratégias do adversário, sementes)
    "rapido":   (DIP_PURAS, ["preto_pla", "branco_pla", "pesado_rapido_mdf", "bandeiras_40_preto"], ["rush", "fanout"], 3),
    "padrao":   (TODAS_DIP, list(ADVERSARIOS), ["rush", "flank", "fanout"], 5),
    "completo": (TODAS_DIP, list(ADVERSARIOS), ["rush", "flank", "fanout"], 20),
}


def opcoes(a):
    """lista de argumentos do combate_*.exe para este adversário."""
    o = ["-c", a["cor"], "-k", a["material"], "-m", str(a["motor"]), "-M", f"{a['massa']:.3f}"]
    if a["bandeira"]:
        o += ["-f", str(a["bandeira"])]
    return o
