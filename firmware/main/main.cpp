#include <cstdint>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "HEARTBEAT";

static void heartbeat_task(void *arg) {
    (void)arg;
    uint32_t count = 0;

    while (true) {
        // TODO 1: imprime com ESP_LOGI(TAG, "tick=%lu", static_cast<unsigned long>(count++));
        ESP_LOGI(TAG, "tick=%lu", static_cast<unsigned long>(count++));
        // TODO 2: espera 1000 ms usando vTaskDelay(pdMS_TO_TICKS(...));
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "boot complete, starting heartbeat task");

    // TODO 3: chama xTaskCreate para arrancar heartbeat_task
    // (stack 3072, prioridade 1, argumento e handle nullptr)
    xTaskCreate(heartbeat_task, "heartbeat", 3072, nullptr, 1, nullptr);
}
