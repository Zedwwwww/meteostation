/* light.c -- ADC light measurement for KY-018 (photoresistor + 10 kOhm divider).
 *
 * ESP8266EX ADC (TOUT) is 10-bit, 0..1.0 V full scale. On NodeMCU boards the A0
 * pin goes through a 220 kOhm / 100 kOhm divider, so A0 accepts roughly 0..3.2 V.
 * The KY-018 module outputs a nonlinear analog voltage; it is NOT calibrated in
 * lux, so this driver reports raw ADC / estimated voltage only.
 */
#include "light.h"

#include "driver/adc.h"

/* NodeMCU A0 full-scale voltage estimate (mV). Calibrate with a multimeter:
 * apply a known A0 voltage, note the ADC raw value, and adjust this macro. */
#define LIGHT_A0_FULL_SCALE_MV   3200U
#define LIGHT_ADC_MAX            1023U
#define LIGHT_SAMPLES            16
#define LIGHT_TRIM_EACH          3      /* drop 3 lowest + 3 highest samples */
#define LIGHT_MEDIAN_N           5      /* temporal median over last N reads */

static uint16_t s_hist[LIGHT_MEDIAN_N];
static int s_hist_cnt = 0;

static void sort_u16(uint16_t *a, int n)
{
    for (int i = 1; i < n; i++) {
        uint16_t v = a[i];
        int j = i - 1;
        while (j >= 0 && a[j] > v) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = v;
    }
}

esp_err_t light_init(void)
{
    adc_config_t cfg;
    cfg.mode = ADC_READ_TOUT_MODE;
    cfg.clk_div = 8;   /* ADC clock = 80 MHz / 8 = 10 MHz */
    s_hist_cnt = 0;
    return adc_init(&cfg);
}

esp_err_t light_read(light_data_t *out)
{
    if (out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    uint16_t buf[LIGHT_SAMPLES];
    for (int i = 0; i < LIGHT_SAMPLES; i++) {
        uint16_t v = 0;
        esp_err_t err = adc_read(&v);
        if (err != ESP_OK) {
            return err;
        }
        buf[i] = v;
    }
    /* Stage 1: trimmed mean of 16 samples (drop 3 lowest + 3 highest). */
    sort_u16(buf, LIGHT_SAMPLES);
    uint32_t sum = 0;
    for (int i = LIGHT_TRIM_EACH; i < LIGHT_SAMPLES - LIGHT_TRIM_EACH; i++) {
        sum += buf[i];
    }
    uint16_t trimmed = (uint16_t)(sum / (LIGHT_SAMPLES - 2 * LIGHT_TRIM_EACH));
    /* Stage 2: temporal 5-point median filter to reject single-read spikes. */
    if (s_hist_cnt < LIGHT_MEDIAN_N) {
        s_hist[s_hist_cnt++] = trimmed;
    } else {
        for (int i = 1; i < LIGHT_MEDIAN_N; i++) {
            s_hist[i - 1] = s_hist[i];
        }
        s_hist[LIGHT_MEDIAN_N - 1] = trimmed;
    }
    uint16_t tmp[LIGHT_MEDIAN_N];
    for (int i = 0; i < s_hist_cnt; i++) {
        tmp[i] = s_hist[i];
    }
    sort_u16(tmp, s_hist_cnt);
    uint16_t raw = tmp[s_hist_cnt / 2];

    out->raw = raw;
    out->voltage_mv = (uint16_t)(((uint32_t)raw * LIGHT_A0_FULL_SCALE_MV) / LIGHT_ADC_MAX);
    return ESP_OK;
}
