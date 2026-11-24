// Update.h de mentira (teste no computador): guarda o que o firmware gravaria na partição de OTA, para o teste conferir a
// gravação pelo navegador (POST /ota) sem flash de verdade.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#define U_FLASH 0

struct UpdateFalso {
  std::string gravado;                  // bytes recebidos desde o begin
  size_t      esperado = 0, cabe = 1900000;
  int         begins = 0, ends = 0, aborts = 0;
  bool        ativo = false, fimOk = false;
  const char* erro = "";
  bool begin(size_t tam, int) {
    begins++; gravado.clear(); esperado = tam;
    if (tam > cabe) { erro = "Not Enough Space"; return false; }
    ativo = true; erro = ""; return true;
  }
  size_t write(const uint8_t* b, size_t n) { if (!ativo) return 0; gravado.append((const char*)b, n); return n; }
  bool end(bool) {
    ends++;
    fimOk = ativo && gravado.size() == esperado;
    if (!fimOk) erro = "Premature end";
    ativo = false;
    return fimOk;
  }
  void abort() { aborts++; ativo = false; }
  const char* errorString() { return erro; }
};
extern UpdateFalso Update;
