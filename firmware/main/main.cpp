#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "cJSON.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "kinematics.hpp"
#include "motor_hal.hpp"
#include "sim_motor_driver.hpp"

static const char *TAG = "HEARTBEAT";

struct DriveCommand {
    float linear_x;            // m/s  (+ forward, - backward)
    float angular_z;           // rad/s (+ left, - right)
    TickType_t timestamp_ticks;
};

static QueueHandle_t cmd_queue = nullptr;

static bool parse_json_command(const char *line, DriveCommand &out_cmd) {
    cJSON *root = cJSON_Parse(line);
    if (root == nullptr) {
        return false;
    }
    bool ok = false;
    if (cJSON_IsObject(root)) {
        const cJSON *t_item = cJSON_GetObjectItemCaseSensitive(root, "T");
        const cJSON *x_item = cJSON_GetObjectItemCaseSensitive(root, "X");
        const cJSON *z_item = cJSON_GetObjectItemCaseSensitive(root, "Z");

        if (cJSON_IsNumber(t_item) && cJSON_IsNumber(x_item) && cJSON_IsNumber(z_item)) {
            if (t_item->valuedouble == 13.0 &&
                std::isfinite(x_item->valuedouble) &&
                std::isfinite(z_item->valuedouble)) {
                out_cmd.linear_x = static_cast<float>(x_item->valuedouble);
                out_cmd.angular_z = static_cast<float>(z_item->valuedouble);
                ok = true;
            }
        }
    }
    cJSON_Delete(root);
    return ok;
}

static void heartbeat_task(void *arg) {
    uint32_t count = 0;
    (void)arg;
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

    static char line_buf[128];
    size_t line_len = 0;
    bool line_overflow = false;
    uint8_t ch = 0;

    while (true) {
        int len = uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(100));
        if (len <= 0) {
            continue;
        }

        if (ch == '\n' || ch == '\r') {
            if (line_overflow) {
                ESP_LOGW("UART", "line too long, dropped");
                line_overflow = false;
            } else if (line_len > 0) {
                line_buf[line_len] = '\0';
                DriveCommand cmd{0.0f, 0.0f, 0};
                if (parse_json_command(line_buf, cmd)) {
                    cmd.timestamp_ticks = xTaskGetTickCount();
                    xQueueOverwrite(cmd_queue, &cmd);
                } else {
                    ESP_LOGW("UART", "invalid json command: %s", line_buf);
                }
            }
            line_len = 0;
            continue;
        }

        if (line_overflow) {
            continue;
        }

        if (line_len < sizeof(line_buf) - 1) {
            line_buf[line_len++] = static_cast<char>(ch);
        } else {
            line_overflow = true;
        }
    }
}

static void motor_control_task(void *arg) {
    IMotorDriver *driver = static_cast<IMotorDriver *>(arg);
    assert(driver != nullptr);
    constexpr float kControlDtSec = 0.02f;
    uint32_t log_divider = 0;
    constexpr TickType_t kControlPeriod = pdMS_TO_TICKS(20);     // 50 Hz
    constexpr TickType_t kWatchdogTimeout = pdMS_TO_TICKS(500);  // 500 ms
    TickType_t last_wake = xTaskGetTickCount();
    DriveCommand cmd{0.0f, 0.0f, 0};
    bool is_moving = false;

    while (true) {
        TickType_t now = xTaskGetTickCount();
        bool has_cmd = (xQueuePeek(cmd_queue, &cmd, 0) == pdTRUE);
        bool timed_out = !has_cmd || ((now - cmd.timestamp_ticks) > kWatchdogTimeout);
        WheelSpeeds target{0.0f, 0.0f};
        log_divider++;
        if (!timed_out) {
            target = compute_wheel_speeds(cmd.linear_x, cmd.angular_z);
            driver->set_pwm(target.left / kMaxWheelSpeedMps, target.right / kMaxWheelSpeedMps);
            is_moving = (cmd.linear_x != 0.0f || cmd.angular_z != 0.0f);
        } else {
            if (is_moving) {
                cmd.linear_x = 0.0f;
                cmd.angular_z = 0.0f;
                is_moving = false;
                ESP_LOGW("WATCHDOG", "timeout! stopping motors");
            }
            driver->set_pwm(0.0f, 0.0f);
        }
        driver->update(kControlDtSec);
        WheelSpeeds measured = driver->read_wheel_speeds();

        if (log_divider >= 10) {
            log_divider = 0;
            if (is_moving) {
                ESP_LOGI("MOTOR", "tgt(L=%.2f R=%.2f) meas(L=%.2f R=%.2f)",
                         target.left, target.right, measured.left, measured.right);
            }
        }
        vTaskDelayUntil(&last_wake, kControlPeriod);
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "boot complete, starting tasks");
    cmd_queue = xQueueCreate(1, sizeof(DriveCommand));
    assert(cmd_queue != nullptr);
    static SimMotorDriver motor_driver(0.15f);

    xTaskCreate(heartbeat_task, "heartbeat", 3072, nullptr, 1, nullptr);
    xTaskCreate(uart_rx_task, "uart_rx", 4096, nullptr, 2, nullptr);
    xTaskCreate(motor_control_task, "motor_control", 3072, static_cast<IMotorDriver *>(&motor_driver), 3, nullptr);
}
