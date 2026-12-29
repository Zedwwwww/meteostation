/* node_mag -- Node C: KY-003 (A3144 Hall switch) on D1 (GPIO5), pushes to gateway A.
 *
 * Wiring: KY-003 S (output) -> D1, + -> 3V3, - -> GND. 3V3 only.
 * A3144 module output is open-collector with a pull-up: no magnet = HIGH (1),
 * magnet near (south pole) = LOW (0). We report mag=1 for "magnet near".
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

#define PIN_MAG      GPIO_NUM_5     /* D1 on NodeMCU silkscreen */
#define NODE_NAME    "c"

static const char *TAG = "nodeC_mag";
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

/* Debounced read: sample 5 times over 10 ms, act when >= 3 agree low.
 * Returns 1 = magnet near (output low), 0 = no magnet (output high). */
static int read_magnet(gpio_num_t pin)
{
    int low_cnt = 0;
    for (int i = 0; i < 5; i++) {
        if (gpio_get_level(pin) == 0) {
            low_cnt++;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return (low_cnt >= 3) ? 1 : 0;
}

static void sensor_task(void *arg)
{
    (void)arg;
    uint32_t seq = 0;
    ESP_LOGI(TAG, "sensor_task started (KY-003 on D1/GPIO5)");
    for (;;) {
        int mag = read_magnet(PIN_MAG);
        seq++;
        char url[192];
        snprintf(url, sizeof(url),
                 "http://%s:%d/api/ingest?node=%s&mag=%d&seq=%u",
                 GATEWAY_HOST, GATEWAY_PORT, NODE_NAME, mag, (unsigned)seq);
        esp_err_t herr = http_get(url);
        ESP_LOGI(TAG, "C/MAG: %s (S level=%d) seq=%u -> gateway %s",
                 mag ? "MAGNET NEAR" : "no magnet",
                 gpio_get_level(PIN_MAG), (unsigned)seq,
                 (herr == ESP_OK) ? "OK" : "FAIL");
        vTaskDelay(pdMS_TO_TICKS(800));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Node C (KY-003 Hall switch on D1/GPIO5) starting, push to http://%s:%d",
             GATEWAY_HOST, GATEWAY_PORT);
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    gpio_set_direction(PIN_MAG, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_MAG, GPIO_PULLUP_ONLY);
    vTaskDelay(pdMS_TO_TICKS(5));
    ESP_LOGI(TAG, "init GPIO5 (D1, input+pullup): idle S level=%d (no magnet = 1)",
             gpio_get_level(PIN_MAG));

    wifi_init_sta();
    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
}
