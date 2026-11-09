// esp_system.h de mentira: o esp_restart() só conta, para o teste conferir que o robô reiniciaria depois da gravação.
#pragma once
extern int g_reinicios;
inline void esp_restart() { g_reinicios++; }
