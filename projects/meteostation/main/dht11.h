/* dht11.h -- hand-written DHT11 single-wire driver interface (no sensor libs). */
#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "driver/gpio.h"

typedef struct {
    int temperature_c10;   /* temperature x10, e.g. 235 = 23.5 C */
    int humidity_pct10;    /* relative humidity x10, e.g. 450 = 45.0 %RH */
    uint8_t raw[5];        /* raw 5 bytes: RH int, RH dec, T int, T dec, checksum */
} dht11_data_t;

/* Configure the 1-Wire data GPIO. Returns ESP_OK on success. */
esp_err_t dht11_init(gpio_num_t pin);

/* Perform one read cycle (start pulse + 40 bits + checksum).
 * Takes about 25 ms. Should not be called more often than once per second. */
esp_err_t dht11_read(dht11_data_t *out);
