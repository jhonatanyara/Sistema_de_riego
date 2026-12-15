#include "agronica.h"
#include "dashboard.h"
#include "wifi_manager.h"

#include "esp_log.h"
#include "nvs_flash.h"

static const char *TAG = "agronica";

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(agronica_init());
    ESP_ERROR_CHECK(wifi_manager_init());
    ESP_ERROR_CHECK(dashboard_start());

    ESP_LOGI(TAG, "Agronica lista. SoftAP: http://192.168.4.1; STA: conectando a " SSID_WIFI);
}
