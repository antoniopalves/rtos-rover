#include <cstdint>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "freertos/queue.h"
#include <cassert>

static const char *TAG = "HEARTBEAT";
struct DriveCommand {
    float linear_x;   // m/s  (+ forward, - backward)
    float angular_z;  // rad/s (+ left, - right)
};

static QueueHandle_t cmd_queue = nullptr;

static void heartbeat_task(void *arg) {
    (void)arg;
    uint32_t count = 0;

    while (true) {
        ESP_LOGI(TAG, "tick=%lu", static_cast<unsigned long>(count++));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

static void uart_rx_task(void *arg) {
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

    uint8_t ch = 0;

    while (true) {
        int len = uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(100));
        if (len <= 0) {
            continue;
        }

        DriveCommand cmd{0.0f, 0.0f};
        bool valid = true;
        switch (ch) {
            case 'w':
            case 'W':
                cmd.linear_x = 0.5f;
                cmd.angular_z = 0.0f;
                break;
            case 's':
            case 'S':
                cmd.linear_x = -0.5f;
                cmd.angular_z = 0.0f;
                break;
            case 'a':
            case 'A':
                cmd.linear_x = 0.0f;
                cmd.angular_z = 1.0f;
                break;
            case 'd':
            case 'D':
                cmd.linear_x = 0.0f;
                cmd.angular_z = -1.0f;
                break;
            case 'x':
            case 'X':
            case ' ':
                cmd.linear_x = 0.0f;
                cmd.angular_z = 0.0f;
                break;
            default:
                valid = false;
                break;
        }
        if (valid) {
         xQueueSend(cmd_queue, &cmd, 0);
        }
    }
}

static void motor_control_task(void *arg) {
    (void)arg;

    DriveCommand cmd{0.0f, 0.0f};
    bool is_moving = false;

    while (true) {
        if (xQueueReceive(cmd_queue, &cmd, pdMS_TO_TICKS(500)) == pdTRUE) {
                ESP_LOGI("MOTOR", "cmd vx=%.2f wz=%.2f", cmd.linear_x, cmd.angular_z);
                is_moving = (cmd.linear_x != 0.0f || cmd.angular_z != 0.0f);
            }
        else if(is_moving){
            ESP_LOGW("WATCHDOG", "timeout! stopping motors (vx=0.00 wz=0.00)");
            is_moving = false;
        }
    }
}


extern "C" void app_main(void) {
    ESP_LOGI(TAG, "boot complete, starting heartbeat task");
    cmd_queue = xQueueCreate(8, sizeof(DriveCommand));
    assert(cmd_queue != nullptr);

    xTaskCreate(heartbeat_task, "heartbeat", 3072, nullptr, 1, nullptr);
    xTaskCreate(uart_rx_task, "uart_rx", 3072, nullptr, 2, nullptr);
    xTaskCreate(motor_control_task, "motor_control", 3072, nullptr, 3, nullptr);
}
