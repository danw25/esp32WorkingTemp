#include <stdio.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/temperature_sensor.h"
#include "rom/ets_sys.h"
#include "led_strip.h"

static const char *TAG = "main";

#define PIN_DO   20
#define PIN_CS   9
#define PIN_CLK  21

#define LED_GPIO     8
#define LED_NUM_LEDS 1

static led_strip_handle_t strip;
static temperature_sensor_handle_t c6_temp;

static void bitbang_init(void)
{
    /* INPUT_OUTPUT mode allows reading back our own output state */
    gpio_config_t out_cfg = {
        .pin_bit_mask = (1ULL << PIN_CS) | (1ULL << PIN_CLK),
        .mode         = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&out_cfg);

    gpio_config_t in_cfg = {
        .pin_bit_mask = (1ULL << PIN_DO),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&in_cfg);

    gpio_set_level(PIN_CS,  1);
    gpio_set_level(PIN_CLK, 0);
}

static void led_init(void)
{
    led_strip_config_t strip_cfg = {
        .strip_gpio_num         = LED_GPIO,
        .max_leds               = LED_NUM_LEDS,
        .led_model              = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
    };
    led_strip_rmt_config_t rmt_cfg = {
        .resolution_hz = 10 * 1000 * 1000,
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &strip));
    led_strip_clear(strip);
}

static void led_set_for_temp(float temp)
{
    uint8_t r = 0, g = 0, b = 0;
    if (temp < 0.0f)        b = 32;
    else if (temp <= 50.0f) g = 32;
    else                    r = 32;
    led_strip_set_pixel(strip, 0, r, g, b);
    led_strip_refresh(strip);
}

static void pin_selftest(void)
{
    ESP_LOGI(TAG, "=== Pin Self-Test ===");

    /* Test CS (GPIO%d) */
    gpio_set_level(PIN_CS, 1); ets_delay_us(10);
    int cs_hi = gpio_get_level(PIN_CS);
    gpio_set_level(PIN_CS, 0); ets_delay_us(10);
    int cs_lo = gpio_get_level(PIN_CS);
    gpio_set_level(PIN_CS, 1);
    ESP_LOGI(TAG, "CS  (GPIO%d): set_hi->%d  set_lo->%d  %s",
             PIN_CS, cs_hi, cs_lo, (cs_hi==1 && cs_lo==0) ? "OK" : "STUCK");

    /* Test CLK (GPIO%d) */
    gpio_set_level(PIN_CLK, 1); ets_delay_us(10);
    int clk_hi = gpio_get_level(PIN_CLK);
    gpio_set_level(PIN_CLK, 0); ets_delay_us(10);
    int clk_lo = gpio_get_level(PIN_CLK);
    ESP_LOGI(TAG, "CLK (GPIO%d): set_hi->%d  set_lo->%d  %s",
             PIN_CLK, clk_hi, clk_lo, (clk_hi==1 && clk_lo==0) ? "OK" : "STUCK");

    /* Test DO (GPIO%d) with CS=HIGH - should read 1 via pull-up */
    gpio_set_level(PIN_CS, 1); ets_delay_us(10);
    int do_idle = gpio_get_level(PIN_DO);
    /* With CS=LOW - sensor should drive DO to bit31 (0 for positive temp) */
    gpio_set_level(PIN_CS, 0); ets_delay_us(5);
    int do_cs = gpio_get_level(PIN_DO);
    gpio_set_level(PIN_CS, 1);
    ESP_LOGI(TAG, "DO  (GPIO%d): CS_hi->%d  CS_lo->%d  (1/0 = sensor responding)",
             PIN_DO, do_idle, do_cs);
    ESP_LOGI(TAG, "====================");
}

static float max31855_read(void)
{
    uint32_t raw = 0;

    gpio_set_level(PIN_CS, 0);
    ets_delay_us(500);

    for (int i = 31; i >= 0; i--) {
        gpio_set_level(PIN_CLK, 1);
        ets_delay_us(500);
        if (gpio_get_level(PIN_DO)) raw |= (1UL << i);
        gpio_set_level(PIN_CLK, 0);
        ets_delay_us(500);
    }

    gpio_set_level(PIN_CS, 1);

    uint8_t b0 = (raw >> 24) & 0xFF;
    uint8_t b1 = (raw >> 16) & 0xFF;
    uint8_t b2 = (raw >>  8) & 0xFF;
    uint8_t b3 =  raw        & 0xFF;
    ESP_LOGD(TAG, "RAW: %02X %02X %02X %02X", b0, b1, b2, b3);

    int16_t internal = (int16_t)((raw >> 4) & 0x0FFF);
    if (internal & 0x0800) internal |= (int16_t)0xF000;
    ESP_LOGI(TAG, "Internal: %.2f C", internal * 0.0625f);

    if (raw & 0x00010000) {
        if (raw & 0x01) ESP_LOGE(TAG, "Fault: open circuit");
        if (raw & 0x02) ESP_LOGE(TAG, "Fault: short to GND");
        if (raw & 0x04) ESP_LOGE(TAG, "Fault: short to VCC");
        return NAN;
    }

    int32_t tc = (int32_t)raw >> 18;
    ESP_LOGI(TAG, "Thermocouple: %.2f C", tc * 0.25f);
    return tc * 0.25f;
}

void app_main(void)
{
    bitbang_init();
    led_init();

    temperature_sensor_config_t ts_cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(10, 50);
    ESP_ERROR_CHECK(temperature_sensor_install(&ts_cfg, &c6_temp));
    ESP_ERROR_CHECK(temperature_sensor_enable(c6_temp));

    vTaskDelay(pdMS_TO_TICKS(200));

    pin_selftest();

    while (1) {
        float temp = max31855_read();
        float c6_t = NAN;
        temperature_sensor_get_celsius(c6_temp, &c6_t);
        ESP_LOGI(TAG, "C6 internal: %.1f C", c6_t);
        if (!isnan(temp)) led_set_for_temp(temp);
        else { led_strip_clear(strip); led_strip_refresh(strip); }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

