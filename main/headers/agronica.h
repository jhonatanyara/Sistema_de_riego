#ifndef AGRONICA_H
#define AGRONICA_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"
#include "driver/gpio.h"

#if CONFIG_IDF_TARGET_ESP32C6
#define PIN_VALVULA GPIO_NUM_2
#define PIN_DOSIFICADOR GPIO_NUM_3
#define ADC_CH_HUMEDAD ADC_CHANNEL_0
#define ADC_CH_LUZ ADC_CHANNEL_1
#else
#define PIN_VALVULA GPIO_NUM_25
#define PIN_DOSIFICADOR GPIO_NUM_26
#define ADC_CH_HUMEDAD ADC_CHANNEL_6
#define ADC_CH_LUZ ADC_CHANNEL_7
#endif

typedef enum {
    AGRONICA_MODE_AUTO = 0,
    AGRONICA_MODE_MANUAL
} agronica_mode_t;

typedef struct {
    int humedad;
    int luz;
    int sim_humedad;
    int sim_luz;
    int umbral_humedad_min;
    int umbral_humedad_max;
    int umbral_luz_max;
    int max_riego_seg;
    int wifi_rssi;
    uint32_t uptime_sec;
    uint32_t free_heap;
    uint32_t sensor_errors;
    uint32_t auth_failures;
    uint32_t riego_ciclos;
    uint32_t valvula_abierta_seg;
    bool sim_mode;
    bool sim_fault;
    bool sensor_ok;
    bool failsafe;
    bool valvula_abierta;
    bool dosificador_activo;
    bool fertirriego;
    bool evitar_sol_alto;
    agronica_mode_t mode;
} agronica_state_t;

esp_err_t agronica_init(void);
void agronica_get_state(agronica_state_t *out);
esp_err_t agronica_set_simulation(bool enabled, int humedad, int luz, bool fault);
esp_err_t agronica_set_settings(agronica_mode_t mode, int min_humedad, int max_humedad,
                                 int max_luz, int max_riego_seg, bool fertirriego,
                                 bool evitar_sol_alto, bool clear_failsafe);
esp_err_t agronica_set_actuator(bool valve, bool enabled);
void agronica_record_auth_failure(void);

#endif
