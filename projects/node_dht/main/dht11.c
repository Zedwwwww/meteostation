/* dht11.c -- DHT11 driver written from the Aosong DHT11 datasheet timing.
 *
 * Timing (datasheet):
 *   - Host pulls data line low for >= 18 ms, then releases it (pull-up high).
 *   - Sensor answers: ~80 us low, ~80 us high, then 40 data bits.
 *   - Each bit: ~50 us low, then high of 26-28 us ("0") or ~70 us ("1").
 *   - Byte order: RH_int, RH_dec, T_int, T_dec, checksum = sum(first 4) & 0xFF.
 *
 * Microsecond timing is measured with the Xtensa CCOUNT register through
 * soc_get_ccount(); cycles per microsecond equals the CPU clock in MHz.
 * This project's sdkconfig runs the CPU at 160 MHz
 * (CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ=160), so 160 cycles = 1 us.
 */
#include "dht11.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/soc.h"
#include "esp_log.h"
#include "sdkconfig.h"

#if defined(CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ)
#define DHT11_CYCLES_PER_US     ((uint32_t)CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ)
#else
#define DHT11_CYCLES_PER_US     160U
#endif
#define DHT11_START_LOW_MS      20
#define DHT11_RESPONSE_TIMEOUT  300U   /* us: any response phase */
#define DHT11_BIT_PHASE_MAX     150U   /* us: low or high phase of one bit */
#define DHT11_BIT_ONE_THRESHOLD 40U    /* us: high > 40 us means logical 1 */

static const char *TAG = "dht11";
static int s_pin = -1;

static esp_err_t wait_for_level(gpio_num_t pin, int level, uint32_t timeout_us)
{
    uint32_t start = soc_get_ccount();
    while (gpio_get_level(pin) != level) {
        if ((soc_get_ccount() - start) > timeout_us * DHT11_CYCLES_PER_US) {
            return ESP_ERR_TIMEOUT;
        }
    }
    return ESP_OK;
}

static void bus_input(gpio_num_t pin)
{
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
}

esp_err_t dht11_init(gpio_num_t pin)
{
    if ((int)pin < 0) {
        return ESP_ERR_INVALID_ARG;
    }
    s_pin = (int)pin;
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
    vTaskDelay(pdMS_TO_TICKS(2));
    /* idling with internal pull-up should read 1; 0 means the line is being
     * pulled to GND externally (unpowered module / short / wrong wiring). */
    ESP_LOGI(TAG, "init GPIO%d with pull-up: idle level=%d (expect 1)", (int)pin, gpio_get_level(pin));
    return ESP_OK;
}

esp_err_t dht11_read(dht11_data_t *out)
{
    if (s_pin < 0 || out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    gpio_num_t pin = (gpio_num_t)s_pin;
    uint8_t raw[5] = {0, 0, 0, 0, 0};
    esp_err_t err;
    int idle_level = gpio_get_level(pin);   /* 1 = pulled up (OK), 0 = shorted to GND */
    ESP_LOGD(TAG, "rd: begin idle=%d", idle_level);

    /* 1. Start signal: host drives low for >= 18 ms.
     * Use open-drain output: writing 1 later simply releases the bus (the
     * internal + module pull-ups take it high), without switching direction
     * in the middle of the microsecond timing. */
    gpio_set_direction(pin, GPIO_MODE_OUTPUT_OD);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
    gpio_set_level(pin, 0);
    vTaskDelay(pdMS_TO_TICKS(DHT11_START_LOW_MS));

    /* 2. Release the bus (open-drain high = high-Z, pulled up externally). */
    ESP_LOGD(TAG, "rd: low 20ms done, releasing");
    gpio_set_level(pin, 1);
    ets_delay_us(30);   /* host high phase 20-40 us */

    /* 3. Sensor response: ~80 us low, ~80 us high, then first bit starts low. */
    err = wait_for_level(pin, 0, DHT11_RESPONSE_TIMEOUT);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "stage1: no response low (DATA line idle=%d; expected 1; check S->D5 and +/->3V3/GND)", idle_level);
        goto fail;
    }
    err = wait_for_level(pin, 1, DHT11_RESPONSE_TIMEOUT);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "stage2: high not seen (idle_before=%d, level_now=%d)", idle_level, gpio_get_level(pin));
        goto fail;
    }
    err = wait_for_level(pin, 0, DHT11_RESPONSE_TIMEOUT);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "stage3: response high never ended (unexpected line state)");
        goto fail;
    }

    /* 4. Read 40 bits with interrupts disabled to keep us-resolution timing. */
    taskENTER_CRITICAL();
    for (int i = 0; i < 40; i++) {
        uint32_t start = soc_get_ccount();
        while (gpio_get_level(pin) == 0) {          /* low phase ~50 us */
            if ((soc_get_ccount() - start) > DHT11_BIT_PHASE_MAX * DHT11_CYCLES_PER_US) {
                break;
            }
        }
        uint32_t high_start = soc_get_ccount();
        while (gpio_get_level(pin) == 1) {          /* high phase: 26-28 or 70 us */
            if ((soc_get_ccount() - high_start) > DHT11_BIT_PHASE_MAX * DHT11_CYCLES_PER_US) {
                break;
            }
        }
        uint32_t high_cycles = soc_get_ccount() - high_start;
        if (high_cycles > DHT11_BIT_ONE_THRESHOLD * DHT11_CYCLES_PER_US) {
            raw[i >> 3] |= (uint8_t)(1U << (7 - (i & 7)));
        }
    }
    taskEXIT_CRITICAL();
    ESP_LOGD(TAG, "rd: bits done raw=%02x %02x %02x %02x %02x", raw[0], raw[1], raw[2], raw[3], raw[4]);

    /* 5. Checksum: low 8 bits of the sum of the first four bytes. */
    uint8_t sum = (uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]);
    if (sum != raw[4]) {
        ESP_LOGW(TAG, "checksum mismatch: calc=0x%02x got=0x%02x", sum, raw[4]);
        return ESP_ERR_INVALID_CRC;
    }

    out->raw[0] = raw[0];
    out->raw[1] = raw[1];
    out->raw[2] = raw[2];
    out->raw[3] = raw[3];
    out->raw[4] = raw[4];
    out->humidity_pct10 = (int)raw[0] * 10 + (int)raw[1];
    out->temperature_c10 = (int)raw[2] * 10 + (int)(raw[3] & 0x7F);
    return ESP_OK;

fail:
    /* Open-drain release: keep the pin hi-Z so the bus is free for next time. */
    gpio_set_level(pin, 1);
    return err;
}
