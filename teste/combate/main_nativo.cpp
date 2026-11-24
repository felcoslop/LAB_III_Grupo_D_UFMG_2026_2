// main_nativo.cpp
// Linha de comando do simulador de combate, para a bateria de lutas e para o CI.
//
// Uso: combate [opções]
//   -s N        semente (posição inicial, ruído dos sensores, estratégia sorteada)
//   -a E        estratégia do Grupo D: rush, flank ou fanout
//   -b E        estratégia do adversário: rush, flank, fanout ou sorteada (padrão)
//   -c COR      cor do adversário: preto (padrão) ou branco
//   -C COR      cor do robô do Grupo D: preto (padrão) ou branco
//   -m RPM      motores do adversário: 1000 (padrão), 600 ou 319
//   -p N        rumo do Grupo D na largada: 0 de frente para o adversário, 1 e 2 de lado, 3 de costas
//               (padrão sorteado)
//   -P N        o mesmo para o adversário
//   -u F        fator no atrito do pneu (padrão 1: 1,15 parado e 1,30 escorregando; 0,8 com pó)
//   -e E        coeficiente de restituição do choque entre os robôs (padrão 0,4)
//   -x N        manobra do empurrão travado do Grupo D (antitrava.h; padrão a do config.h)
//   -X N        manobra do adversário (padrão 0, só detecta)
//   -t S        segundos de luta depois dos 5 s parados (padrão 90)
//   -n GRAUS    desvio do rumo na largada, o quanto o operador desalinha o robô (padrão 1,7 graus)
//   -q MIN,MAX  distância das três pessoas (dois operadores e o juiz) à borda do dojô, em metros (padrão 0.9,1.3)
//   -F FISICA   simples (padrão, contas à mão do fisica.cpp) ou mujoco (precisa de MUJOCO=1 no compila.sh)
//   -M KG       massa do adversário (padrão 0,98); -W KG massa do Grupo D
//   -k MAT      corpo do adversário: pla (padrão) ou mdf (chapa de MDF)
//   -c mdf      cor do adversário: MDF cru (refletância 0,45), conta como claro
//   -f MM       bandeiras laterais do adversário, abertas na largada (mm a mais por lado); -g MM o mesmo no Grupo D
//   -G X,H[,IZZ] centro de massa do Grupo D: X mm à frente do eixo (padrão 26,9), H mm de altura (24) e Izz em g.m² (2,5)
//   -d BITS     chave DIP crua do Grupo D (0 a 15, bit 0 = DIP 1 ... bit 3 = DIP 4); -D BITS o mesmo no adversário
//               (com DIP4_FUNCAO 1, 0 e 15 ligam o perfil escuro; a via 4 liga o rastreio)
//   -r ARQ      grava o rastro da luta em JSON (um quadro a cada 20 ms)
//   -v          mostra o Log dos dois firmwares
// Saída: uma linha CSV com o resultado (cabeçalho com -H).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "combate.h"
#include "hal_combate.h"

using namespace cb;

static int estrategia(const char* s) {
  if (!strcmp(s, "rush")) return 0;
  if (!strcmp(s, "flank")) return 1;
  if (!strcmp(s, "fanout")) return 2;
  return -1;
}

static const char* CAB = "semente,estr_a,estr_b,cor_b,motor_b,vencedor,motivo,tempo,contato,levantado_a,levantado_b,"
                         "aquec_a,aquec_b,destravas_a,destravas_b,prim_contato,f_max,largada_a,largada_b,manobras_a,manobras_b";

int main(int argc, char** argv) {
  Config c;
  std::string rastro;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto prox = [&]() { return i + 1 < argc ? argv[++i] : (char*)""; };
    if (a == "-s") c.semente = (uint32_t)atol(prox());
    else if (a == "-a") c.estrA = std::max(0, estrategia(prox()));
    else if (a == "-b") c.estrB = estrategia(prox());
    else if (a == "-c") { const char* v = prox(); c.brancoB = !strcmp(v, "branco") || !strcmp(v, "mdf"); if (!strcmp(v, "mdf")) c.reflB = 0.45; }
    else if (a == "-M") c.massaB = atof(prox());
    else if (a == "-W") c.massaA = atof(prox());
    else if (a == "-k") c.materialB = !strcmp(prox(), "mdf");
    else if (a == "-f") c.bandeiraB = atof(prox());
    else if (a == "-g") c.bandeiraA = atof(prox());
    else if (a == "-G" || a == "-H2") { double x = -1000, h = -1, iz = -1; sscanf(prox(), "%lf,%lf,%lf", &x, &h, &iz); c.cgA[0] = x; c.cgA[1] = h; c.cgA[2] = iz; }
    else if (a == "-d") c.dipA = atoi(prox());
    else if (a == "-D") c.dipB = atoi(prox());
    else if (a == "-C") c.brancoA = !strcmp(prox(), "branco");
    else if (a == "-m") { int m = atoi(prox()); c.rpmB = m == 319 || m == 600 ? m : 1000; }
    else if (a == "-p") c.posA = atoi(prox());
    else if (a == "-P") c.posB = atoi(prox());
    else if (a == "-u") c.atrito = atof(prox());
    else if (a == "-e") c.restit = atof(prox());
    else if (a == "-x") c.manobraA = atoi(prox());
    else if (a == "-X") c.manobraB = atoi(prox());
    else if (a == "-t") c.tRound = atof(prox());
    else if (a == "-n") c.ruidoRumo = atof(prox()) * M_PI / 180.0;
    else if (a == "-q") { double lo = 0.9, hi = 1.3; if (sscanf(prox(), "%lf,%lf", &lo, &hi) == 2) { c.pessoasMin = lo; c.pessoasMax = hi; } }
    else if (a == "-F") c.mujoco = !strcmp(prox(), "mujoco");
    else if (a == "-r") rastro = prox();
    else if (a == "-v") verboso = true;
    else if (a == "-H") { puts(CAB); return 0; }
  }
  inicia(c);
  FILE* f = rastro.empty() ? nullptr : fopen(rastro.c_str(), "w");
  if (f) fprintf(f, "{\"quadros\":[\n");
  bool primeiro = true;
  int estB = -1;
  while (true) {
    bool segue = passo(20);
    const Mundo& M = mundoAtual();
    if (f) {
      fprintf(f, "%s[%.3f", primeiro ? "" : ",\n", M.t);
      for (int k = 0; k < 2; k++) {
        const Robo& rb = M.r[k];
        double ex, ey;
        rb.eixo(ex, ey);
        FwLeitura l; leFirmware(k, l);
        fprintf(f, ",%.4f,%.4f,%.4f,%.2f,%.2f,%.3f,%.3f,%d,%d,%d", ex, ey, rb.th, rb.angE, rb.angD, rb.arfagem, rb.rolagem,
                rb.fora ? 1 : 0, l.estado, l.opVisto ? 1 : 0);
      }
      fprintf(f, "]");
      primeiro = false;
    }
    if (!segue) break;
  }
  FwLeitura lb; leFirmware(1, lb); estB = lb.estrategia;
  FwLeitura la; leFirmware(0, la); int estA = la.estrategia;
  const Resultado& R = resultado();
  const Estatistica& E = estatistica();
  if (f) {
    fprintf(f, "\n],\"config\":{\"semente\":%u,\"dipA\":%d,\"dipB\":%d,\"massaA\":%.3f,\"massaB\":%.3f,\"materialB\":%d,\"bandeiraA\":%.0f,\"bandeiraB\":%.0f,\"rpmB\":%d,\"brancoB\":%d,\"reflB\":%.2f},",
            c.semente, c.dipA, c.dipB, c.massaA > 0 ? c.massaA : c.massa, c.massaB > 0 ? c.massaB : c.massa, c.materialB, c.bandeiraA,
            c.bandeiraB, c.rpmB, c.brancoB ? 1 : 0, c.reflB);
    fprintf(f, "\"vencedor\":%d,\"motivo\":\"%s\",\"tempo\":%.2f,\"liberado\":%.3f,\"estados\":[", R.vencedor,
            nomeMotivo(R.motivo), R.tempo, tLiberado());
    for (int k = 0; k < api(0).nEstados(); k++) fprintf(f, "%s\"%s\"", k ? "," : "", api(0).nomeEstado(k));
    fprintf(f, "]}\n");
    fclose(f);
  }
  static const char* EST[] = {"rush", "flank", "fanout"};
  printf("%u,%s,%s,%s,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%d,%d,%.2f,%.1f,%d,%d,%d,%d\n", c.semente, EST[estA < 0 || estA > 2 ? c.estrA : estA],
         EST[estB < 0 ? 0 : estB], c.brancoB ? "branco" : "preto", c.rpmB, R.vencedor, R.motivo, R.tempo,
         E.tContato, E.tLevantado[0], E.tLevantado[1], E.aquecMax[0], E.aquecMax[1], E.destravas[0], E.destravas[1],
         E.tPrimContato, E.fMaxContato, E.jeito[0], E.jeito[1], E.manobras[0], E.manobras[1]);
  return 0;
}
