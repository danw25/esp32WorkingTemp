#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "led_strip.h"

static const char *TAG = "main";

/* ESP32-C6-DevKitC-1 onboard WS2812 RGB LED on GPIO 8 */
#define LED_GPIO        8
#define LED_STRIP_LEN   1

void app_main(void)
{
    led_strip_config_t strip_cfg = {
        .strip_gpio_num = LED_GPIO,
        .max_leds = LED_STRIP_LEN,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
    };
    led_strip_rmt_config_t rmt_cfg = {
        .resolution_hz = 10 * 1000 * 1000, /* 10 MHz */
    };

    led_strip_handle_t strip;
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &strip));
    led_strip_clear(strip);

    bool on = false;
    int count = 0;
    while (1) {
        if (on) {
            /* green */
            led_strip_set_pixel(strip, 0, 0, 32, 0);
        } else {
            led_strip_clear(strip);
        }
        led_strip_refresh(strip);
        on = !on;
        ESP_LOGI(TAG, "Hello from ESP32-C6! tick=%d", count++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
