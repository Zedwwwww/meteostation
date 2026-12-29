/* node_dht -- Node B: DHT11 on D2 (GPIO4), pushes to gateway A via HTTP.
 * Wiring: KY-015 left S -> D2, middle + -> 3V3, right - -> GND. 3V3 only!
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_client.h"
#include "nvs_flash.h"
#include "lwip/err.h"
#include "lwip/sys.h"

#include "driver/gpio.h"
#include "wifi_creds.h"
#include "dht11.h"

#define PIN_DHT11   GPIO_NUM_4     /* D2 on NodeMCU silkscreen */
#define NODE_NAME   "b"

static const char *TAG = "nodeB";
static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0
static int s_retry_num = 0;

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < WIFI_MAX_RETRY) {
            s_retry_num++;
            ESP_LOGW(TAG, "Wi-Fi disconnected, retry %d/%d", s_retry_num, WIFI_MAX_RETRY);
        } else {
            s_retry_num = 0;
            ESP_LOGW(TAG, "Wi-Fi retries exhausted, new cycle");
        }
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "got ip:%s", ip4addr_ntoa(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();
    tcpip_adapter_init();
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "wifi_init_sta finished, waiting for IP...");
    xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, portMAX_DELAY);
}

static esp_err_t http_get(const char *url)
{
    esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_GET,
        .timeout_ms = 3000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client == NULL) {
        return ESP_FAIL;
    }
    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int code = esp_http_client_get_status_code(client);
        if (code != 200) {
            ESP_LOGW(TAG, "gateway http status=%d", code);
            err = ESP_FAIL;
        }
    }
    esp_http_client_cleanup(client);
    return err;
}

static void sensor_task(void *arg)
{
    (void)arg;
    uint32_t seq = 0;
    ESP_LOGI(TAG, "sensor_task started (DHT11 on D2/GPIO4)");
    for (;;) {
        dht11_data_t d;
        esp_err_t err = dht11_read(&d);
        if (err == ESP_OK) {
            seq++;
            char url[192];
            snprintf(url, sizeof(url),
                     "http://%s:%d/api/ingest?node=%s&temp_c10=%d&hum_pct10=%d&seq=%u",
                     GATEWAY_HOST, GATEWAY_PORT, NODE_NAME,
                     d.temperature_c10, d.humidity_pct10, (unsigned)seq);
            esp_err_t herr = http_get(url);
            ESP_LOGI(TAG, "B/DHT11: T=%d.%d C H=%d.%d %%RH seq=%u -> gateway %s",
                     d.temperature_c10 / 10, d.temperature_c10 % 10,
                     d.humidity_pct10 / 10, d.humidity_pct10 % 10, (unsigned)seq,
                     (herr == ESP_OK) ? "OK" : "FAIL");
        } else {
            ESP_LOGW(TAG, "DHT11 read failed (err=%d)", err);
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Node B (DHT11 on D2/GPIO4) starting, push to http://%s:%d", GATEWAY_HOST, GATEWAY_PORT);
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_ERROR_CHECK(dht11_init(PIN_DHT11));
    wifi_init_sta();
    BaseType_t ok = xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "sensor_task create=%d", (int)ok);
}
