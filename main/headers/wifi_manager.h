#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stddef.h>

#include "esp_err.h"

#define SSID_WIFI "POCO"
#define PASS_WIFI "123456789"
#define AGRONICA_AP_SSID "Agronica-Demo"
#define AGRONICA_AP_PASS "12345678"

esp_err_t wifi_manager_init(void);
void wifi_manager_get_network(char *ssid, size_t ssid_len, char *ip, size_t ip_len);
int wifi_manager_get_rssi(void);

#endif
