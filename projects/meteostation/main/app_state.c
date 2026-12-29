/* app_state.c -- mutex-protected shared snapshot (gateway A). */
#include "app_state.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static app_state_t s_state;
static SemaphoreHandle_t s_lock;

/* Median-of-3 temporal filter for node-B temperature/humidity (DHT11). */
static int s_t_hist[3];
static int s_h_hist[3];
static int s_hist_n = 0;

static int median_of(int *arr, int n)
{
    int tmp[3];
    for (int i = 0; i < n; i++) tmp[i] = arr[i];
    for (int i = 1; i < n; i++) {
        int v = tmp[i], j = i - 1;
        while (j >= 0 && tmp[j] > v) { tmp[j + 1] = tmp[j]; j--; }
        tmp[j + 1] = v;
    }
    return tmp[n / 2];
}

void app_state_init(void)
{
    memset(&s_state, 0, sizeof(s_state));
    s_lock = xSemaphoreCreateMutex();
}

static void lock(void)
{
    if (s_lock) xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void unlock(void)
{
    if (s_lock) xSemaphoreGive(s_lock);
}

void app_state_set_light(uint16_t raw, uint16_t mv)
{
    lock();
    s_state.light_raw = raw;
    s_state.light_mv = mv;
    s_state.light_seq++;
    unlock();
}

void app_state_set_dht(int temp_c10, int hum_pct10, uint32_t seq)
{
    /* push into 3-deep window then take median to reject single-frame spikes */
    if (s_hist_n < 3) {
        s_t_hist[s_hist_n] = temp_c10;
        s_h_hist[s_hist_n] = hum_pct10;
        s_hist_n++;
    } else {
        s_t_hist[0] = s_t_hist[1]; s_t_hist[1] = s_t_hist[2]; s_t_hist[2] = temp_c10;
        s_h_hist[0] = s_h_hist[1]; s_h_hist[1] = s_h_hist[2]; s_h_hist[2] = hum_pct10;
    }
    int ft = median_of(s_t_hist, s_hist_n);
    int fh = median_of(s_h_hist, s_hist_n);
    lock();
    s_state.dht_ok = 1;
    s_state.temp_c10 = ft;
    s_state.hum_pct10 = fh;
    s_state.dht_seq = seq;
    s_state.dht_tick = (uint32_t)xTaskGetTickCount();
    unlock();
}

void app_state_set_mag(int mag, uint32_t seq)
{
    lock();
    s_state.mag_ok = 1;
    s_state.mag = mag ? 1 : 0;
    s_state.mag_seq = seq;
    s_state.mag_tick = (uint32_t)xTaskGetTickCount();
    unlock();
}

void app_state_get(app_state_t *out)
{
    if (out == NULL) return;
    lock();
    memcpy(out, &s_state, sizeof(*out));
    unlock();
}
