#include <cstdint>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"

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

static void uart_echo_task(void *arg) {
    (void)arg;

    uart_config_t uart_cfg{};
    uart_cfg.baud_rate = 115200;
    uart_cfg.data_bits = UART_DATA_8_BITS;
    uart_cfg.parity = UART_PARITY_DISABLE;
    uart_cfg.stop_bits = UART_STOP_BITS_1;
    uart_cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart_cfg.source_clk = UART_SCLK_DEFAULT;

    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &uart_cfg));
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 1024, 0, 0, nullptr, 0));

    uint8_t rx_buf[64];

    while (true) {
        // TODO 3: le bytes com timeout de 100 ms:
        int len = uart_read_bytes(UART_NUM_0, rx_buf, sizeof(rx_buf), pdMS_TO_TICKS(100));
        if (len>0)
            {
                uart_write_bytes(UART_NUM_0, rx_buf, len);
            }
    }
}


extern "C" void app_main(void) {
    ESP_LOGI(TAG, "boot complete, starting heartbeat task");

    xTaskCreate(heartbeat_task, "heartbeat", 3072, nullptr, 1, nullptr);
    xTaskCreate(uart_echo_task, "uart_echo", 3072, nullptr, 2, nullptr);
}
