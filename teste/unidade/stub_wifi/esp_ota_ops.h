// esp_ota_ops.h de mentira: o teste escolhe se a tabela de partições tem lugar para o firmware novo (OTA).
#pragma once
#include <cstddef>
struct esp_partition_t { int falso; };
extern bool g_particao_ota;            // true: existe a outra metade da memória para gravar
inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) {
  static esp_partition_t p{1};
  return g_particao_ota ? &p : NULL;
}
