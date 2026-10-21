#pragma once
#include <stdbool.h>
#include "esp_err.h"
typedef void *esp_http_client_handle_t;
#define HTTP_METHOD_POST 1
#define HTTP_METHOD_GET 0
#define HTTP_EVENT_ON_DATA 5
typedef struct { int event_id, data_len; void *data, *user_data; esp_http_client_handle_t client; } esp_http_client_event_t;
typedef struct {
    const char *url;
    int method, timeout_ms;
    esp_err_t (*crt_bundle_attach)(void *);
    esp_err_t (*event_handler)(esp_http_client_event_t *);
    void *user_data;
    bool disable_auto_redirect;
    int buffer_size, buffer_size_tx;
} esp_http_client_config_t;
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config);
esp_err_t esp_http_client_set_header(esp_http_client_handle_t client, const char *key, const char *value);
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t client, const char *body, int size);
esp_err_t esp_http_client_perform(esp_http_client_handle_t client);
int esp_http_client_get_status_code(esp_http_client_handle_t client);
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t client);
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t client);
