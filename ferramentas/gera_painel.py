# gera_painel.py
# Este script monta o painel completo, com o three.js embutido, em um único arquivo HTML que
# abre direto no navegador, sem internet. Uso: python ferramentas/gera_painel.py
# Saídas: painel/painel_sumo.html e firmware/sumo_esp32/src/painel_gz.h, o mesmo painel comprimido (gzip) que o
# robô entrega em http://192.168.4.1 com USAR_WIFI 1 (WIFI_SERVE_PAINEL no config.h). O script precisa rodar de novo
# toda vez que o painel/painel_src.html mudar.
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
dados = html.encode("utf-8")
cab = os.path.join(raiz, "firmware", "sumo_esp32", "src", "painel_gz.h")


def no_cabecalho(caminho):
    """Bytes do painel que já estão no cabeçalho (descomprimidos), ou None."""
    if not os.path.exists(caminho):
        return None
    txt = open(caminho, encoding="utf-8").read()
    m = re.search(r"PAINEL_GZ\[\] = \{(.*?)\};", txt, re.S)
    if not m:
        return None
    try:
        return gzip.decompress(bytes(int(x) for x in m.group(1).replace("\n", "").split(",") if x.strip()))
    except (OSError, ValueError):
        return None


if no_cabecalho(cab) == dados:
    print("painel_gz.h: já atualizado")
else:
    gz = gzip.compress(dados, compresslevel=9, mtime=0)
    linhas = [",".join(str(b) for b in gz[i:i + 40]) for i in range(0, len(gz), 40)]
    os.makedirs(os.path.dirname(cab), exist_ok=True)
    with open(cab, "w", encoding="utf-8", newline="\n") as f:
        f.write("// painel_gz.h\n")
        f.write("// Gerado por ferramentas/gera_painel.py a partir do painel/painel_sumo.html: não edite à mão.\n")
        f.write("// É o painel inteiro comprimido em gzip, que o telemetria.cpp entrega em http://192.168.4.1 (WIFI_SERVE_PAINEL).\n")
        f.write("// Fica na pasta src/ para a Arduino IDE não abrir este arquivo grande numa aba.\n")
        f.write("#pragma once\n#include <stdint.h>\n#include <stddef.h>\n\n")
        f.write(f"// {len(dados)} bytes de HTML, {len(gz)} bytes comprimidos\n")
        f.write("static const uint8_t PAINEL_GZ[] = {\n")
        f.write(",\n".join(linhas))
        f.write("\n};\nstatic const size_t PAINEL_GZ_N = sizeof(PAINEL_GZ);\n")
    print(f"painel_gz.h: {len(gz) / 1024:.0f} KB comprimidos")
