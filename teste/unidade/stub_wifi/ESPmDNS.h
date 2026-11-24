// ESPmDNS.h de mentira (teste no computador): o mDNS não faz nada.
#pragma once
struct MDNSFalso {
  bool begin(const char*) { return true; }
  void addService(const char*, const char*, int) {}
  void end() {}
  int arduinoPorta = -1; bool arduinoSenha = false;
  void enableArduino(int porta, bool senha) { arduinoPorta = porta; arduinoSenha = senha; }
};
extern MDNSFalso MDNS;
