#include "wifi_manager.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "agronica_wifi";
static SemaphoreHandle_t network_mutex;
static esp_netif_t *ap_netif;
static char current_ssid[33] = AGRONICA_AP_SSID;
static char current_ip[16] = "192.168.4.1";

static void print_access_box(const char *sta_ip)
{
    printf("\n+----------------------------------------------+\n");
    if (sta_ip != NULL && sta_ip[0] != '\0') {
        printf("| Hotspot POCO:       http://%s\n", sta_ip);
    } else {
        printf("| Hotspot POCO:       conectando...\n");
    }
    printf("| SoftAP Agronica:    http://192.168.4.1\n");
    printf("+----------------------------------------------+\n\n");
}

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "STA desconectada; reintentando sin detener el SoftAP");
        (void)esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        char ip[16];
        esp_ip4addr_ntoa(&event->ip_info.ip, ip, sizeof(ip));
        xSemaphoreTake(network_mutex, portMAX_DELAY);
        snprintf(current_ip, sizeof(current_ip), "%s", ip);
        snprintf(current_ssid, sizeof(current_ssid), "%s", SSID_WIFI);
        xSemaphoreGive(network_mutex);
        ESP_LOGI(TAG, "STA conectada a " SSID_WIFI " con IP %s", ip);
        print_access_box(ip);
    }
}

esp_err_t wifi_manager_init(void)
{
    network_mutex = xSemaphoreCreateMutex();
    if (network_mutex == NULL) return ESP_ERR_NO_MEM;
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "No se pudo inicializar esp_netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "No se pudo crear event loop");
    ap_netif = esp_netif_create_default_wifi_ap();
    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
    if (ap_netif == NULL || sta_netif == NULL) return ESP_FAIL;

    esp_netif_ip_info_t ap_ip = {0};
    ESP_RETURN_ON_ERROR(esp_netif_str_to_ip4("192.168.4.1", &ap_ip.ip), TAG, "IP AP invalida");
    ESP_RETURN_ON_ERROR(esp_netif_str_to_ip4("192.168.4.1", &ap_ip.gw), TAG, "Gateway AP invalido");
    ESP_RETURN_ON_ERROR(esp_netif_str_to_ip4("255.255.255.0", &ap_ip.netmask), TAG, "Mascara AP invalida");
    ESP_RETURN_ON_ERROR(esp_netif_dhcps_stop(ap_netif), TAG, "No se pudo detener DHCP AP");
    ESP_RETURN_ON_ERROR(esp_netif_set_ip_info(ap_netif, &ap_ip), TAG, "No se pudo fijar IP AP");
    ESP_RETURN_ON_ERROR(esp_netif_dhcps_start(ap_netif), TAG, "No se pudo iniciar DHCP AP");

    wifi_init_config_t wifi_init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&wifi_init), TAG, "No se pudo inicializar Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL),
                        TAG, "No se pudo registrar eventos Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL),
                        TAG, "No se pudo registrar eventos IP");

    wifi_config_t ap_config = {0};
    snprintf((char *)ap_config.ap.ssid, sizeof(ap_config.ap.ssid), "%s", AGRONICA_AP_SSID);
    snprintf((char *)ap_config.ap.password, sizeof(ap_config.ap.password), "%s", AGRONICA_AP_PASS);
    ap_config.ap.ssid_len = strlen(AGRONICA_AP_SSID);
    ap_config.ap.channel = 6;
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;

    wifi_config_t sta_config = {0};
    snprintf((char *)sta_config.sta.ssid, sizeof(sta_config.sta.ssid), "%s", SSID_WIFI);
    snprintf((char *)sta_config.sta.password, sizeof(sta_config.sta.password), "%s", PASS_WIFI);
    sta_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_APSTA), TAG, "No se pudo activar AP+STA");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap_config), TAG, "No se pudo configurar SoftAP");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &sta_config), TAG, "No se pudo configurar STA");
    ESP_RETURN_ON_ERROR(esp_wifi_set_ps(WIFI_PS_NONE), TAG, "No se pudo desactivar power save");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "No se pudo iniciar Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_wifi_connect(), TAG, "No se pudo iniciar conexión STA");
    print_access_box(NULL);
    return ESP_OK;
}

void wifi_manager_get_network(char *ssid, size_t ssid_len, char *ip, size_t ip_len)
{
    if (network_mutex == NULL) return;
    xSemaphoreTake(network_mutex, portMAX_DELAY);
    if (ssid != NULL && ssid_len > 0) snprintf(ssid, ssid_len, "%s", current_ssid);
    if (ip != NULL && ip_len > 0) snprintf(ip, ip_len, "%s", current_ip);
    xSemaphoreGive(network_mutex);
}

int wifi_manager_get_rssi(void)
{
    wifi_ap_record_t record;
    return esp_wifi_sta_get_ap_info(&record) == ESP_OK ? record.rssi : -127;
}
