#include "usage_http.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_timer.h"

#define RESPONSE_MAX (12 * 1024)
typedef struct { char *body; size_t length; int64_t deadline; bool overflow; } response_t;
static esp_err_t receive(esp_http_client_event_t *event)
{
    response_t *r = event->user_data;
    if (esp_timer_get_time() > r->deadline) return ESP_FAIL;
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0) return ESP_OK;
    if ((size_t)event->data_len > RESPONSE_MAX - r->length) { r->overflow = true; return ESP_FAIL; }
    memcpy(r->body + r->length, event->data, event->data_len);
    r->length += event->data_len;
    r->body[r->length] = 0;
    return ESP_OK;
}
bool usage_http_fetch(const usage_http_request_t *request, usage_http_parse_t parse,
                      void *context, char *note, size_t note_size)
{
    if (time(NULL) < 1700000000) { snprintf(note, note_size, "Waiting for NTP"); return false; }
    response_t response = {.body = calloc(1, RESPONSE_MAX + 1), .deadline = esp_timer_get_time() + 20000000};
    if (!response.body) { snprintf(note, note_size, "Not enough memory"); return false; }
    esp_http_client_config_t config = {
        .url = request->url, .method = request->body ? HTTP_METHOD_POST : HTTP_METHOD_GET,
        .timeout_ms = 10000, .crt_bundle_attach = esp_crt_bundle_attach,
        .event_handler = receive, .user_data = &response, .disable_auto_redirect = true,
        .buffer_size = 1024, .buffer_size_tx = 3072,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) { free(response.body); snprintf(note, note_size, "HTTP allocation failed"); return false; }
    esp_err_t e = ESP_OK;
    for (size_t i = 0; i < request->header_count && e == ESP_OK; i++)
        e = esp_http_client_set_header(client, request->headers[i].name, request->headers[i].value);
    if (request->body && e == ESP_OK) e = esp_http_client_set_post_field(client, request->body, strlen(request->body));
    if (e == ESP_OK) e = esp_http_client_perform(client);
    int http = esp_http_client_get_status_code(client);
    bool success = false;
    if (response.overflow) snprintf(note, note_size, "Response too large");
    else if (http == 401 || http == 403) snprintf(note, note_size, "HTTP %d: update credentials", http);
    else if (e != ESP_OK || !esp_http_client_is_complete_data_received(client)) snprintf(note, note_size, "Network/TLS error");
    else if (http < 200 || http >= 300) snprintf(note, note_size, "HTTP %d", http);
    else if (!(success = parse(response.body, context))) snprintf(note, note_size, "Invalid usage response");
    else snprintf(note, note_size, "Updated");
    esp_http_client_cleanup(client);
    free(response.body);
    return success;
}
