#include "dashboard.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "agronica.h"
#include "wifi_manager.h"
#include "esp_http_server.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "agronica_http";
static const char API_TOKEN[] = "AGRONICA-2026";
extern const uint8_t _binary_index_html_start[] asm("_binary_index_html_start");
extern const uint8_t _binary_index_html_end[] asm("_binary_index_html_end");

static void set_cors(httpd_req_t *req)
{
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Authorization, Content-Type");
}

static esp_err_t json_response(httpd_req_t *req, const char *status, const char *body)
{
    set_cors(req);
    httpd_resp_set_type(req, "application/json");
    if (status != NULL) httpd_resp_set_status(req, status);
    return httpd_resp_sendstr(req, body);
}

static bool authorized(httpd_req_t *req)
{
    size_t len = httpd_req_get_hdr_value_len(req, "Authorization");
    char header[128];
    if (len == 0 || len >= sizeof(header)) {
        agronica_record_auth_failure();
        return false;
    }
    if (httpd_req_get_hdr_value_str(req, "Authorization", header, sizeof(header)) != ESP_OK) {
        agronica_record_auth_failure();
        return false;
    }
    char expected[sizeof(API_TOKEN) + sizeof("Bearer ") - 1];
    snprintf(expected, sizeof(expected), "Bearer %s", API_TOKEN);
    if (strcmp(header, expected) != 0) {
        agronica_record_auth_failure();
        return false;
    }
    return true;
}

static esp_err_t unauthorized(httpd_req_t *req)
{
    return json_response(req, "401 Unauthorized", "{\"error\":\"Authorization Bearer invalida\"}");
}

static bool query_value(const char *query, const char *key, char *out, size_t out_len)
{
    size_t key_len = strlen(key);
    const char *cursor = query;
    while (cursor != NULL && *cursor != '\0') {
        const char *end = strchr(cursor, '&');
        size_t pair_len = end == NULL ? strlen(cursor) : (size_t)(end - cursor);
        if (pair_len > key_len && memcmp(cursor, key, key_len) == 0 && cursor[key_len] == '=') {
            size_t value_len = pair_len - key_len - 1;
            if (value_len >= out_len) return false;
            memcpy(out, cursor + key_len + 1, value_len);
            out[value_len] = '\0';
            return true;
        }
        cursor = end == NULL ? NULL : end + 1;
    }
    return false;
}

static bool json_value(const char *json, const char *key, char *out, size_t out_len)
{
    const char *cursor = json;
    while ((cursor = strchr(cursor, '"')) != NULL) {
        const char *key_start = ++cursor;
        while (*cursor != '\0' && (*cursor != '"' || (cursor > key_start && cursor[-1] == '\\'))) cursor++;
        if (*cursor == '\0') return false;
        size_t key_len = (size_t)(cursor - key_start);
        cursor++;
        while (isspace((unsigned char)*cursor)) cursor++;
        if (*cursor != ':') continue;
        if (strlen(key) != key_len || memcmp(key_start, key, key_len) != 0) continue;
        cursor++;
        while (isspace((unsigned char)*cursor)) cursor++;
        if (*cursor == '"') {
            cursor++;
            size_t copied = 0;
            while (*cursor != '\0' && (*cursor != '"' || (copied > 0 && cursor[-1] == '\\'))) {
                if (copied + 1 >= out_len) return false;
                out[copied++] = *cursor++;
            }
            if (*cursor != '"') return false;
            out[copied] = '\0';
            return true;
        }
        size_t copied = 0;
        while (*cursor != '\0' && *cursor != ',' && *cursor != '}' && !isspace((unsigned char)*cursor)) {
            if (copied + 1 >= out_len) return false;
            out[copied++] = *cursor++;
        }
        if (copied == 0) return false;
        out[copied] = '\0';
        return true;
    }
    return false;
}

static bool json_int(const char *json, const char *key, int *out)
{
    char value[24];
    if (!json_value(json, key, value, sizeof(value))) return false;
    char *end = NULL;
    long parsed = strtol(value, &end, 10);
    if (end == value || *end != '\0' || parsed < -2147483647L || parsed > 2147483647L) return false;
    *out = (int)parsed;
    return true;
}

static bool json_bool(const char *json, const char *key, bool *out)
{
    char value[8];
    if (!json_value(json, key, value, sizeof(value))) return false;
    if (strcmp(value, "true") == 0) *out = true;
    else if (strcmp(value, "false") == 0) *out = false;
    else return false;
    return true;
}

static esp_err_t read_body(httpd_req_t *req, char *body, size_t capacity)
{
    if (req->content_len == 0 || req->content_len >= capacity) return ESP_ERR_INVALID_SIZE;
    size_t received = 0;
    while (received < req->content_len) {
        int amount = httpd_req_recv(req, body + received, req->content_len - received);
        if (amount <= 0) return ESP_FAIL;
        received += amount;
    }
    body[received] = '\0';
    return ESP_OK;
}

static esp_err_t root_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)_binary_index_html_start,
                           _binary_index_html_end - _binary_index_html_start);
}

static esp_err_t status_handler(httpd_req_t *req)
{
    agronica_state_t s;
    char ssid[33] = {0};
    char ip[16] = {0};
    char payload[1024];
    agronica_get_state(&s);
    wifi_manager_get_network(ssid, sizeof(ssid), ip, sizeof(ip));
    s.wifi_rssi = wifi_manager_get_rssi();
    snprintf(payload, sizeof(payload),
             "{\"sensors\":{\"humidity\":%d,\"light\":%d},"
             "\"actuators\":{\"valve\":%s,\"doser\":%s},"
             "\"mode\":\"%s\",\"thresholds\":{\"humidityMin\":%d,\"humidityMax\":%d,"
             "\"lightMax\":%d,\"maxWateringSec\":%d},"
             "\"simMode\":%s,\"sensorOk\":%s,\"failsafe\":%s,"
             "\"fertirriego\":%s,\"avoidHighSun\":%s,"
             "\"network\":{\"ssid\":\"%s\",\"ip\":\"%s\",\"wifiRssi\":%d},"
             "\"health\":{\"uptimeSec\":%u,\"freeHeap\":%u,\"sensorErrors\":%u,"
             "\"authFailures\":%u,\"wateringCycles\":%u,\"valveOpenSec\":%u}}",
             s.humedad, s.luz,
             s.valvula_abierta ? "true" : "false", s.dosificador_activo ? "true" : "false",
             s.mode == AGRONICA_MODE_AUTO ? "AUTO" : "MANUAL",
             s.umbral_humedad_min, s.umbral_humedad_max, s.umbral_luz_max, s.max_riego_seg,
             s.sim_mode ? "true" : "false", s.sensor_ok ? "true" : "false",
             s.failsafe ? "true" : "false", s.fertirriego ? "true" : "false",
             s.evitar_sol_alto ? "true" : "false", ssid, ip, s.wifi_rssi,
             (unsigned)s.uptime_sec, (unsigned)s.free_heap, (unsigned)s.sensor_errors,
             (unsigned)s.auth_failures, (unsigned)s.riego_ciclos, (unsigned)s.valvula_abierta_seg);
    return json_response(req, NULL, payload);
}

static esp_err_t actuator_handler(httpd_req_t *req)
{
    if (!authorized(req)) return unauthorized(req);
    char query[96];
    char device[24];
    char value[8];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        !query_value(query, "d", device, sizeof(device)) ||
        !query_value(query, "s", value, sizeof(value)) ||
        (strcmp(value, "0") != 0 && strcmp(value, "1") != 0) ||
        (strcmp(device, "valvula") != 0 && strcmp(device, "dosificador") != 0)) {
        return json_response(req, "400 Bad Request", "{\"error\":\"Parametros d/s invalidos\"}");
    }
    esp_err_t err = agronica_set_actuator(strcmp(device, "valvula") == 0, strcmp(value, "1") == 0);
    if (err != ESP_OK) return json_response(req, "409 Conflict", "{\"error\":\"Actuador bloqueado; verifique MANUAL y failsafe\"}");
    return json_response(req, NULL, "{\"ok\":true}");
}

static esp_err_t settings_handler(httpd_req_t *req)
{
    if (!authorized(req)) return unauthorized(req);
    char body[513];
    if (read_body(req, body, sizeof(body)) != ESP_OK) {
        return json_response(req, "400 Bad Request", "{\"error\":\"Cuerpo JSON ausente o demasiado grande\"}");
    }
    agronica_state_t s;
    agronica_get_state(&s);
    int min_h = s.umbral_humedad_min, max_h = s.umbral_humedad_max;
    int max_l = s.umbral_luz_max, max_time = s.max_riego_seg;
    bool fert = s.fertirriego, avoid_sun = s.evitar_sol_alto, clear = false;
    bool parsed;
    parsed = json_int(body, "humidityMin", &min_h); if (!parsed && strstr(body, "\"humidityMin\"") != NULL) goto invalid;
    parsed = json_int(body, "humidityMax", &max_h); if (!parsed && strstr(body, "\"humidityMax\"") != NULL) goto invalid;
    parsed = json_int(body, "lightMax", &max_l); if (!parsed && strstr(body, "\"lightMax\"") != NULL) goto invalid;
    parsed = json_int(body, "maxWateringSec", &max_time); if (!parsed && strstr(body, "\"maxWateringSec\"") != NULL) goto invalid;
    parsed = json_bool(body, "fertirriego", &fert); if (!parsed && strstr(body, "\"fertirriego\"") != NULL) goto invalid;
    parsed = json_bool(body, "avoidHighSun", &avoid_sun); if (!parsed && strstr(body, "\"avoidHighSun\"") != NULL) goto invalid;
    parsed = json_bool(body, "clearFailsafe", &clear); if (!parsed && strstr(body, "\"clearFailsafe\"") != NULL) goto invalid;
    agronica_mode_t mode = s.mode;
    char mode_text[16];
    if (json_value(body, "mode", mode_text, sizeof(mode_text))) {
        if (strcmp(mode_text, "AUTO") == 0) mode = AGRONICA_MODE_AUTO;
        else if (strcmp(mode_text, "MANUAL") == 0) mode = AGRONICA_MODE_MANUAL;
        else goto invalid;
    } else if (strstr(body, "\"mode\"") != NULL) goto invalid;
    if (agronica_set_settings(mode, min_h, max_h, max_l, max_time, fert, avoid_sun, clear) != ESP_OK) goto invalid;
    return json_response(req, NULL, "{\"ok\":true}");

invalid:
    return json_response(req, "400 Bad Request", "{\"error\":\"Configuracion fuera de rango o JSON invalido\"}");
}

static esp_err_t simulation_handler(httpd_req_t *req)
{
    if (!authorized(req)) return unauthorized(req);
    char body[513];
    if (read_body(req, body, sizeof(body)) != ESP_OK) {
        return json_response(req, "400 Bad Request", "{\"error\":\"Cuerpo JSON ausente o demasiado grande\"}");
    }
    agronica_state_t s;
    agronica_get_state(&s);
    int humidity = s.sim_humedad, light = s.sim_luz;
    bool enabled = s.sim_mode, fault = s.sim_fault;
    bool parsed;
    parsed = json_int(body, "humidity", &humidity); if (!parsed && strstr(body, "\"humidity\"") != NULL) goto invalid;
    parsed = json_int(body, "light", &light); if (!parsed && strstr(body, "\"light\"") != NULL) goto invalid;
    parsed = json_bool(body, "simMode", &enabled); if (!parsed && strstr(body, "\"simMode\"") != NULL) goto invalid;
    parsed = json_bool(body, "fault", &fault); if (!parsed && strstr(body, "\"fault\"") != NULL) goto invalid;
    if (agronica_set_simulation(enabled, humidity, light, fault) != ESP_OK) goto invalid;
    return json_response(req, NULL, "{\"ok\":true}");

invalid:
    return json_response(req, "400 Bad Request", "{\"error\":\"Simulacion fuera de rango o JSON invalido\"}");
}

esp_err_t dashboard_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t server = NULL;
    ESP_LOGI(TAG, "Iniciando servidor HTTP");
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) return err;

    const httpd_uri_t root = {.uri = "/", .method = HTTP_GET, .handler = root_handler};
    const httpd_uri_t data = {.uri = "/data", .method = HTTP_GET, .handler = status_handler};
    const httpd_uri_t status = {.uri = "/api/status", .method = HTTP_GET, .handler = status_handler};
    const httpd_uri_t actuator = {.uri = "/actuador", .method = HTTP_GET, .handler = actuator_handler};
    const httpd_uri_t settings = {.uri = "/api/settings", .method = HTTP_POST, .handler = settings_handler};
    const httpd_uri_t simulation = {.uri = "/api/sim", .method = HTTP_POST, .handler = simulation_handler};
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &root), TAG, "No se registro /");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &data), TAG, "No se registro /data");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &status), TAG, "No se registro /api/status");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &actuator), TAG, "No se registro /actuador");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &settings), TAG, "No se registro /api/settings");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(server, &simulation), TAG, "No se registro /api/sim");
    return ESP_OK;
}
