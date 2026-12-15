#include "agronica.h"

#include <string.h>

#include "esp_err.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static const char *TAG = "agronica_ctrl";
static const char *NVS_NAMESPACE = "agronica";
static const char *NVS_AUTH_KEY = "auth_failures";
static SemaphoreHandle_t state_mutex;
static SemaphoreHandle_t auth_nvs_mutex;
static agronica_state_t state;
static adc_oneshot_unit_handle_t adc_handle;
static bool adc_ready;
static bool sensor_fault_latched;
static int64_t started_at_us;
static int64_t valve_opened_at_us;
static uint64_t closed_valve_total_us;

static int clamp_percent(int value)
{
    if (value < 0) return 0;
    if (value > 100) return 100;
    return value;
}

static void set_outputs_locked(bool valve, bool doser)
{
    state.valvula_abierta = valve;
    state.dosificador_activo = doser;
    gpio_set_level(PIN_VALVULA, valve ? 1 : 0);
    gpio_set_level(PIN_DOSIFICADOR, doser ? 1 : 0);
}

static void latch_failsafe_locked(void)
{
    if (!state.failsafe) {
        state.failsafe = true;
        state.sensor_errors++;
        ESP_LOGE(TAG, "Failsafe activado: salidas en LOW");
    }
    if (state.valvula_abierta) {
        closed_valve_total_us += esp_timer_get_time() - valve_opened_at_us;
        valve_opened_at_us = 0;
    }
    set_outputs_locked(false, false);
}

static esp_err_t read_percent(adc_channel_t channel, bool invert, int *percent)
{
    int raw = 0;
    esp_err_t err = adc_oneshot_read(adc_handle, channel, &raw);
    if (err != ESP_OK) return err;
    if (raw <= 2 || raw >= 4093) return ESP_ERR_INVALID_RESPONSE;
    int scaled = (raw * 100) / 4095;
    *percent = invert ? 100 - scaled : scaled;
    return ESP_OK;
}

static void update_real_sensors(int *humidity, int *light, bool *ok)
{
    int h = 0;
    int l = 0;
    esp_err_t h_err = adc_ready ? read_percent(ADC_CH_HUMEDAD, true, &h) : ESP_ERR_INVALID_STATE;
    esp_err_t l_err = adc_ready ? read_percent(ADC_CH_LUZ, false, &l) : ESP_ERR_INVALID_STATE;
    *ok = h_err == ESP_OK && l_err == ESP_OK;
    *humidity = h;
    *light = l;
}

static void control_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        int humidity = 0;
        int light = 0;
        bool sensors_ok = true;
        bool sim_mode;

        xSemaphoreTake(state_mutex, portMAX_DELAY);
        sim_mode = state.sim_mode;
        if (sim_mode) {
            humidity = state.sim_humedad;
            light = state.sim_luz;
            sensors_ok = !state.sim_fault;
        }
        xSemaphoreGive(state_mutex);

        if (!sim_mode) update_real_sensors(&humidity, &light, &sensors_ok);

        int64_t now = esp_timer_get_time();
        xSemaphoreTake(state_mutex, portMAX_DELAY);
        state.humedad = clamp_percent(humidity);
        state.luz = clamp_percent(light);
        state.sensor_ok = sensors_ok;
        state.uptime_sec = (uint32_t)((now - started_at_us) / 1000000);
        state.free_heap = esp_get_free_heap_size();

        if (state.mode == AGRONICA_MODE_AUTO && !sensors_ok) {
            if (!sensor_fault_latched) {
                sensor_fault_latched = true;
                latch_failsafe_locked();
            }
        } else if (sensors_ok) {
            sensor_fault_latched = false;
        }

        if (state.valvula_abierta && valve_opened_at_us > 0 &&
            now - valve_opened_at_us >= (int64_t)state.max_riego_seg * 1000000) {
            latch_failsafe_locked();
        }

        if (state.mode == AGRONICA_MODE_AUTO && !state.failsafe && sensors_ok) {
            bool valve = state.valvula_abierta;
            if (state.evitar_sol_alto && state.luz > state.umbral_luz_max) {
                valve = false;
            } else if (state.humedad < state.umbral_humedad_min) {
                valve = true;
            } else if (state.humedad >= state.umbral_humedad_max) {
                valve = false;
            }
            if (valve != state.valvula_abierta) {
                if (valve) {
                    valve_opened_at_us = now;
                    state.riego_ciclos++;
                } else if (valve_opened_at_us > 0) {
                    closed_valve_total_us += now - valve_opened_at_us;
                    valve_opened_at_us = 0;
                }
            }
            set_outputs_locked(valve, valve && state.fertirriego);
        } else if (state.mode == AGRONICA_MODE_AUTO && state.failsafe) {
            set_outputs_locked(false, false);
        }

        uint64_t open_total = closed_valve_total_us;
        if (state.valvula_abierta && valve_opened_at_us > 0) {
            open_total += (uint64_t)(now - valve_opened_at_us);
        }
        state.valvula_abierta_seg = (uint32_t)(open_total / 1000000);
        xSemaphoreGive(state_mutex);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(500));
    }
}

esp_err_t agronica_init(void)
{
    state_mutex = xSemaphoreCreateMutex();
    auth_nvs_mutex = xSemaphoreCreateMutex();
    if (state_mutex == NULL || auth_nvs_mutex == NULL) return ESP_ERR_NO_MEM;
    memset(&state, 0, sizeof(state));
    state.mode = AGRONICA_MODE_AUTO;
    state.umbral_humedad_min = 35;
    state.umbral_humedad_max = 60;
    state.umbral_luz_max = 85;
    state.max_riego_seg = 60;
    state.sensor_ok = true;
    state.fertirriego = false;
    state.evitar_sol_alto = true;
    state.sim_humedad = 50;
    state.sim_luz = 40;
    started_at_us = esp_timer_get_time();

    gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << PIN_VALVULA) | (1ULL << PIN_DOSIFICADOR),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_RETURN_ON_ERROR(gpio_config(&outputs), TAG, "No se pudieron configurar salidas");
    ESP_RETURN_ON_ERROR(gpio_set_level(PIN_VALVULA, 0), TAG, "No se pudo cerrar válvula");
    ESP_RETURN_ON_ERROR(gpio_set_level(PIN_DOSIFICADOR, 0), TAG, "No se pudo apagar dosificador");

    adc_oneshot_unit_init_cfg_t adc_init = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE
    };
    esp_err_t adc_err = adc_oneshot_new_unit(&adc_init, &adc_handle);
    if (adc_err == ESP_OK) {
        adc_oneshot_chan_cfg_t adc_config = {
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT
        };
        adc_err = adc_oneshot_config_channel(adc_handle, ADC_CH_HUMEDAD, &adc_config);
        if (adc_err == ESP_OK) adc_err = adc_oneshot_config_channel(adc_handle, ADC_CH_LUZ, &adc_config);
    }
    adc_ready = adc_err == ESP_OK;
    if (!adc_ready) ESP_LOGW(TAG, "ADC no disponible (%s); controlador estable en modo fail-safe", esp_err_to_name(adc_err));

    if (xTaskCreate(control_task, "agronica_ctrl", 4096, NULL, 5, NULL) != pdPASS) return ESP_ERR_NO_MEM;

    xSemaphoreTake(auth_nvs_mutex, portMAX_DELAY);
    nvs_handle_t nvs_handle;
    esp_err_t nvs_err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (nvs_err == ESP_OK) {
        nvs_err = nvs_get_u32(nvs_handle, NVS_AUTH_KEY, &state.auth_failures);
        nvs_close(nvs_handle);
        if (nvs_err != ESP_OK && nvs_err != ESP_ERR_NVS_NOT_FOUND) {
            xSemaphoreGive(auth_nvs_mutex);
            return nvs_err;
        }
    } else if (nvs_err != ESP_ERR_NVS_NOT_FOUND) {
        xSemaphoreGive(auth_nvs_mutex);
        return nvs_err;
    }
    xSemaphoreGive(auth_nvs_mutex);
    return ESP_OK;
}

void agronica_get_state(agronica_state_t *out)
{
    if (out == NULL || state_mutex == NULL) return;
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    *out = state;
    xSemaphoreGive(state_mutex);
}

esp_err_t agronica_set_simulation(bool enabled, int humidity, int light, bool fault)
{
    if (humidity < 0 || humidity > 100 || light < 0 || light > 100) return ESP_ERR_INVALID_ARG;
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    state.sim_mode = enabled;
    state.sim_humedad = humidity;
    state.sim_luz = light;
    state.sim_fault = fault;
    xSemaphoreGive(state_mutex);
    return ESP_OK;
}

esp_err_t agronica_set_settings(agronica_mode_t mode, int min_humidity, int max_humidity,
                                 int max_light, int max_watering_seconds, bool fertirriego,
                                 bool avoid_high_sun, bool clear_failsafe)
{
    if ((mode != AGRONICA_MODE_AUTO && mode != AGRONICA_MODE_MANUAL) ||
        min_humidity < 0 || max_humidity > 100 || min_humidity >= max_humidity ||
        max_light < 0 || max_light > 100 || max_watering_seconds < 1 ||
        max_watering_seconds > 3600) return ESP_ERR_INVALID_ARG;
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    state.mode = mode;
    state.umbral_humedad_min = min_humidity;
    state.umbral_humedad_max = max_humidity;
    state.umbral_luz_max = max_light;
    state.max_riego_seg = max_watering_seconds;
    state.fertirriego = fertirriego;
    state.evitar_sol_alto = avoid_high_sun;
    bool source_healthy = state.sim_mode ? !state.sim_fault : state.sensor_ok;
    if (clear_failsafe && source_healthy) {
        state.failsafe = false;
        sensor_fault_latched = false;
    }
    if (mode == AGRONICA_MODE_MANUAL && state.failsafe) set_outputs_locked(false, false);
    xSemaphoreGive(state_mutex);
    return ESP_OK;
}

esp_err_t agronica_set_actuator(bool valve, bool enabled)
{
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    if (state.mode != AGRONICA_MODE_MANUAL || state.failsafe) {
        xSemaphoreGive(state_mutex);
        return ESP_ERR_INVALID_STATE;
    }
    int64_t now = esp_timer_get_time();
    if (state.valvula_abierta && valve_opened_at_us > 0 &&
        now - valve_opened_at_us >= (int64_t)state.max_riego_seg * 1000000) {
        latch_failsafe_locked();
        xSemaphoreGive(state_mutex);
        return ESP_ERR_INVALID_STATE;
    }
    bool new_valve = valve ? enabled : state.valvula_abierta;
    bool new_doser = valve ? (enabled && state.dosificador_activo) : (enabled && new_valve);
    if (new_doser && !new_valve) {
        xSemaphoreGive(state_mutex);
        return ESP_ERR_INVALID_ARG;
    }
    if (new_valve != state.valvula_abierta) {
        if (new_valve) {
            valve_opened_at_us = esp_timer_get_time();
            state.riego_ciclos++;
        } else if (valve_opened_at_us > 0) {
            closed_valve_total_us += now - valve_opened_at_us;
            valve_opened_at_us = 0;
        }
    }
    set_outputs_locked(new_valve, new_doser);
    xSemaphoreGive(state_mutex);
    return ESP_OK;
}

void agronica_record_auth_failure(void)
{
    uint32_t failures = 0;
    xSemaphoreTake(auth_nvs_mutex, portMAX_DELAY);
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        (void)nvs_get_u32(handle, NVS_AUTH_KEY, &failures);
        failures++;
        err = nvs_set_u32(handle, NVS_AUTH_KEY, failures);
        if (err == ESP_OK) err = nvs_commit(handle);
        nvs_close(handle);
    }
    if (err != ESP_OK) ESP_LOGE(TAG, "No se pudo persistir auth_failures: %s", esp_err_to_name(err));
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    state.auth_failures = failures;
    xSemaphoreGive(state_mutex);
    xSemaphoreGive(auth_nvs_mutex);
}
