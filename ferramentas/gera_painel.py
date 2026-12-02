# gera_painel.py
# Este script monta o painel completo, com o three.js embutido, em um único arquivo HTML que
# abre direto no navegador, sem internet. Uso: python ferramentas/gera_painel.py
# Saídas: painel/painel_sumo.html e firmware/sumo_esp32/src/painel_gz.h, o painel comprimido (gzip) que o robô entrega
# em http://192.168.4.1 com USAR_WIFI 1 (WIFI_SERVE_PAINEL no config.h), em três partes: a página sem o three.js, a
# vista 3D separada e o controle remoto (painel/controle.html, em http://192.168.4.1/controle). O script precisa rodar de
# novo toda vez que o painel/painel_src.html ou o painel/controle.html mudar.
# O cabeçalho só é escrito de novo quando o painel que está nele (descomprimido) é diferente do novo: assim o
# arquivo não muda só porque outra versão do zlib comprimiu os mesmos bytes de outro jeito (o CI confere os dois).
import gzip
import os
import re

aqui = os.path.dirname(os.path.abspath(__file__))
raiz = os.path.join(aqui, "..")
src = open(os.path.join(raiz, "painel", "painel_src.html"), encoding="utf-8").read()
three = open(os.path.join(raiz, "painel", "vendor", "three.min.js"), encoding="utf-8").read()
orbit = open(os.path.join(raiz, "painel", "vendor", "OrbitControls.js"), encoding="utf-8").read()
# as marcações /*THREE_JS*/ e /*ORBIT_JS*/ do painel_src.html são trocadas pelas bibliotecas
html = src.replace("<script>/*THREE_JS*/</script>", "<script>/* three.js r147 (MIT) */\n" + three + "</script>") \
          .replace("<script>/*ORBIT_JS*/</script>", "<script>/* OrbitControls (MIT) */\n" + orbit + "</script>")
# newline="\n" mantém o arquivo igual em Windows e Linux (o CI confere se ele está atualizado)
with open(os.path.join(raiz, "painel", "painel_sumo.html"), "w", encoding="utf-8", newline="\n") as f:
    f.write(html)
print(f"painel: {len(html) / 1024:.0f} KB")

# ---- painel comprimido para o firmware ----
# O robô entrega duas partes: a página sem o three.js (PAINEL_GZ, uns 50 KB, que abre rápido pelo Wi-Fi) e a vista 3D
# (PAINEL3D_GZ, three.js e OrbitControls, uns 155 KB), que a página busca em /3d.js só quando o botão dela pede.
leve = src.replace("<script>/*THREE_JS*/</script>", "").replace("<script>/*ORBIT_JS*/</script>", "")
tres_d = "/* three.js r147 (MIT) */\n" + three + "\n/* OrbitControls (MIT) */\n" + orbit
controle = open(os.path.join(raiz, "painel", "controle.html"), encoding="utf-8").read()
partes = {"PAINEL_GZ": leve.encode("utf-8"), "PAINEL3D_GZ": tres_d.encode("utf-8"), "CONTROLE_GZ": controle.encode("utf-8")}
cab = os.path.join(raiz, "firmware", "sumo_esp32", "src", "painel_gz.h")


def no_cabecalho(caminho):
    """Bytes de cada parte que já está no cabeçalho (descomprimidos), ou None."""
    if not os.path.exists(caminho):
        return None
    txt = open(caminho, encoding="utf-8").read()
    achou = {}
    for nome in partes:
        m = re.search(r"\b" + nome + r"\[\] = \{(.*?)\};", txt, re.S)
        if not m:
            return None
        try:
            achou[nome] = gzip.decompress(bytes(int(x) for x in m.group(1).replace("\n", "").split(",") if x.strip()))
        except (OSError, ValueError):
            return None
    return achou


if no_cabecalho(cab) == partes:
    print("painel_gz.h: já atualizado")
else:
    os.makedirs(os.path.dirname(cab), exist_ok=True)
    with open(cab, "w", encoding="utf-8", newline="\n") as f:
        f.write("// painel_gz.h\n")
        f.write("// Gerado por ferramentas/gera_painel.py a partir do painel/painel_src.html e do painel/controle.html: não edite à mão.\n")
        f.write("// PAINEL_GZ é a página do painel sem o three.js, PAINEL3D_GZ é a vista 3D (three.js e OrbitControls) e CONTROLE_GZ é o\n")
        f.write("// controle remoto (painel/controle.html), em gzip, que o telemetria.cpp entrega em http://192.168.4.1, em /3d.js e em\n")
        f.write("// /controle (WIFI_SERVE_PAINEL).\n")
        f.write("// Fica na pasta src/ para a Arduino IDE não abrir este arquivo grande numa aba.\n")
        f.write("#pragma once\n#include <stdint.h>\n#include <stddef.h>\n")
        for nome, dados in partes.items():
            gz = gzip.compress(dados, compresslevel=9, mtime=0)
            linhas = [",".join(str(b) for b in gz[i:i + 40]) for i in range(0, len(gz), 40)]
            f.write(f"\n// {len(dados)} bytes sem compressão, {len(gz)} bytes comprimidos\n")
            f.write(f"static const uint8_t {nome}[] = {{\n")
            f.write(",\n".join(linhas))
            f.write(f"\n}};\nstatic const size_t {nome}_N = sizeof({nome});\n")
            print(f"painel_gz.h: {nome} com {len(gz) / 1024:.0f} KB comprimidos")
