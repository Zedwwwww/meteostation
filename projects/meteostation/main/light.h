/* light.h -- KY-018 photoresistor module read through the ESP8266 ADC (TOUT pin). */
#pragma once

#include <stdint.h>
#include "esp_err.h"

typedef struct {
    uint16_t raw;         /* 10-bit ADC value 0..1023 (1 LSB = 1/1023 V at TOUT) */
    uint16_t voltage_mv;  /* estimated voltage at the module signal pin, millivolts */
} light_data_t;

esp_err_t light_init(void);
esp_err_t light_read(light_data_t *out);
