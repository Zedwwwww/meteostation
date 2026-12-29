/* app_state.h -- thread-safe snapshot: local light (node A) + remote nodes B/C. */
#pragma once

#include <stdint.h>

typedef struct {
    uint16_t light_raw;
    uint16_t light_mv;
    uint32_t light_seq;
    int dht_ok;            /* last ingest from node B (DHT11) succeeded */
    int temp_c10;          /* DHT11 temperature x10 */
    int hum_pct10;         /* DHT11 humidity x10 */
    uint32_t dht_seq;
    uint32_t dht_tick;     /* FreeRTOS tick of last node-B ingest */
    int mag_ok;            /* last ingest from node C (KY-003 Hall) succeeded */
    int mag;               /* 1 = magnet near (A3144 output low), 0 = no magnet */
    uint32_t mag_seq;
    uint32_t mag_tick;     /* FreeRTOS tick of last node-C ingest */
} app_state_t;

void app_state_init(void);
void app_state_set_light(uint16_t raw, uint16_t mv);
void app_state_set_dht(int temp_c10, int hum_pct10, uint32_t seq);
void app_state_set_mag(int mag, uint32_t seq);
void app_state_get(app_state_t *out);
