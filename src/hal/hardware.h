#pragma once
#include "../ui/input.h"
#include "esp_err.h"
#include <time.h>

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
/* A three-second pulsed alert temporarily overrides the requested app tone. */
void buzzer_alert(void);
void buzzer_alert_stop(void);
void buzzer_tick(uint32_t now);
sensor_reading_t sensor_read(bool thermistor);
void clock_update(bool online);
/* Reads local time (UTC+8); returns false until a valid time is available. */
bool clock_read(struct tm *out);
/* Writes "HH:MM"; returns false until the time has been synced. */
bool clock_text(char out[6]);

#ifdef __cplusplus
}
#endif
