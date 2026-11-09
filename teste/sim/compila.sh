#!/usr/bin/env bash
# Compilação do simulador de luta (software in the loop): os módulos do firmware entram como
# estão, com o Arduino de mentira de teste/sim/stub, na geometria do robô montado, com os 7
# sensores de oponente, com os motores ligados e sem o rádio (USAR_WIFI 0: o computador não tem o WiFi.h). Usado pelo CI e pelo workflow da página.
# Uso: bash teste/sim/compila.sh [saída] [flags extras do g++]
# Os sensores de oponente vêm do ambiente: QTD_TOF (7 se vazio) e TOF5_FRENTE_TRAS (0; 1 com 5 usa FE, FC, FD, TE e TD).
set -euo pipefail
cd "$(dirname "$0")/../.."
FW=firmware/sumo_esp32
SAIDA=${1:-teste/sim/luta}
shift || true
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -I teste/sim/stub -I teste/sim -I $FW \
  -DGEOMETRIA_BANCADA=0 -DUSAR_MOTORES=1 -DUSAR_WIFI=0 -DQTD_TOF=${QTD_TOF:-7} -DTOF5_FRENTE_TRAS=${TOF5_FRENTE_TRAS:-0} "$@" \
  teste/sim/luta.cpp teste/sim/mundo.cpp teste/sim/hal.cpp \
  $FW/percepcao.cpp $FW/oponente.cpp $FW/rastreador.cpp $FW/borda.cpp $FW/estados.cpp \
  $FW/cinematica.cpp $FW/motores.cpp $FW/telemetria.cpp $FW/arena.cpp $FW/chave.cpp $FW/antitrava.cpp \
  -o "$SAIDA"
echo "simulador em $SAIDA"
