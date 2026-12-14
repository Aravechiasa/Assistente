#include "wake.h"
#include "esp_afe_config.h"
#include "esp_afe_sr_iface.h"
#include "esp_afe_sr_models.h"
#include "model_path.h"
#include "config.h"

static const esp_afe_sr_iface_t *afe = nullptr;
static esp_afe_sr_data_t *afeData = nullptr;
static size_t chunk = 0;
static volatile bool detected = false;
static String modelName;

// Tarefa que recebe os resultados do esp-sr e marca quando a palavra é ouvida
static void fetchTask(void *) {
  for (;;) {
    afe_fetch_result_t *res = afe->fetch(afeData);
    if (!res || res->ret_value == ESP_FAIL) {
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    if (res->wakeup_state == WAKENET_DETECTED) detected = true;
  }
}

bool wakeBegin() {
  srmodel_list_t *models = esp_srmodel_init("model");
  if (!models) return false;
  char *wn = esp_srmodel_filter(models, ESP_WN_PREFIX, nullptr);
  if (!wn) return false;
  modelName = wn;

  afe_config_t *cfg = afe_config_init("M", models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
  if (!cfg) return false;
  cfg->aec_init = false;                               // sem sinal de referência do alto-falante
  cfg->vad_init = false;                               // a detecção de fala é feita no main
  cfg->memory_alloc_mode = AFE_MEMORY_ALLOC_MORE_PSRAM;
  afe = esp_afe_handle_from_config(cfg);
  afeData = afe ? afe->create_from_config(cfg) : nullptr;
  afe_config_free(cfg);
  if (!afeData) return false;

  chunk = afe->get_feed_chunksize(afeData);
#if WAKE_THRESHOLD > 0
  afe->set_wakenet_threshold(afeData, 1, WAKE_THRESHOLD / 100.0f);
#endif
  xTaskCreatePinnedToCore(fetchTask, "wake", 8 * 1024, nullptr, 5, nullptr, 1);
  return true;
}

bool wakeReady() { return afeData != nullptr; }
const char *wakeName() { return modelName.c_str(); }
size_t wakeChunkSize() { return chunk; }
void wakeFeed(const int16_t *samples) { if (afeData) afe->feed(afeData, samples); }

bool wakeDetected() {
  if (!detected) return false;
  detected = false;
  return true;
}

void wakeReset() {
  if (afeData) afe->reset_buffer(afeData);
  detected = false;
}
