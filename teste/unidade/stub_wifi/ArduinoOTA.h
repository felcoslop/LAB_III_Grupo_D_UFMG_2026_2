// ArduinoOTA.h de mentira (teste no computador): guarda a configuração e as chamadas para o teste conferir, e deixa o
// teste disparar os callbacks como se uma gravação estivesse acontecendo.
#pragma once
#include <functional>
#include <string>

typedef enum { OTA_AUTH_ERROR, OTA_BEGIN_ERROR, OTA_CONNECT_ERROR, OTA_RECEIVE_ERROR, OTA_END_ERROR } ota_error_t;

struct ArduinoOTAFalso {
  std::string hostname, senha;
  int porta = -1, begins = 0, ends = 0, handles = 0;
  bool mdns = true;
  std::function<void()> inicio, fim;
  std::function<void(unsigned int, unsigned int)> progresso;
  std::function<void(ota_error_t)> erro;
  ArduinoOTAFalso& setHostname(const char* h) { hostname = h; return *this; }
  ArduinoOTAFalso& setPort(int p) { porta = p; return *this; }
  ArduinoOTAFalso& setPassword(const char* s) { senha = s; return *this; }
  ArduinoOTAFalso& setMdnsEnabled(bool m) { mdns = m; return *this; }
  ArduinoOTAFalso& onStart(std::function<void()> f) { inicio = f; return *this; }
  ArduinoOTAFalso& onEnd(std::function<void()> f) { fim = f; return *this; }
  ArduinoOTAFalso& onProgress(std::function<void(unsigned int, unsigned int)> f) { progresso = f; return *this; }
  ArduinoOTAFalso& onError(std::function<void(ota_error_t)> f) { erro = f; return *this; }
  void begin() { begins++; }
  void end() { ends++; }
  void handle() { handles++; }
};
extern ArduinoOTAFalso ArduinoOTA;
