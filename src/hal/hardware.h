#pragma once
#include "../ui/input.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct { int raw, level; float volts, celsius; } sensor_reading_t;
esp_err_t hardware_init(void);
uint32_t hardware_millis(void);
void buttons_poll(uint32_t now, input_handler_t handler, void *user);
bool button_pressed(shell_key_t key);
int button_pin(shell_key_t key);
void buzzer_play(int frequency);
void buzzer_stop(void);
sensor_reading_t sensor_read(bool thermistor);
void clock_update(bool online);
/* Writes "HH:MM"; returns false until the time has been synced. */
bool clock_text(char out[6]);

#ifdef __cplusplus
}
#endif
