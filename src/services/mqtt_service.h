#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    char host[65]; uint16_t port;
    char username[65],password[65],topic[97],message[129];
} mqtt_settings_t;
typedef struct { bool running,connected; char note[64]; } mqtt_snapshot_t;
void mqtt_settings_default(mqtt_settings_t *c);
bool mqtt_settings_valid(const mqtt_settings_t *c);
esp_err_t mqtt_settings_load(mqtt_settings_t *c);
esp_err_t mqtt_settings_save(const mqtt_settings_t *c);
esp_err_t mqtt_service_init(void);
void mqtt_service_snapshot(mqtt_snapshot_t *out);
bool mqtt_service_connect(const mqtt_settings_t *c);
bool mqtt_service_disconnect(void);
bool mqtt_service_publish(const char *topic,const char *message);

#ifdef __cplusplus
}
#endif
