/* web_server.h -- HTTP server: "/" page and "/api/data" JSON endpoint. */
#pragma once

#include "esp_err.h"

esp_err_t web_server_start(void);
