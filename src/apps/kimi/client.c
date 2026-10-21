#include "client.h"
#include "apps/shared/usage_http.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "nvs.h"
#ifndef KIMI_INITIAL_TOKEN
#if __has_include("KimiConfig.h")
#include "KimiConfig.h"
#endif
#endif
#ifndef KIMI_INITIAL_TOKEN
#define KIMI_INITIAL_TOKEN ""
#endif

static SemaphoreHandle_t lock;
static kimi_snapshot_t status;
static bool running;
static unsigned generation;
typedef struct {
    kimi_settings_t settings;
    kimi_usage_t usage;
    unsigned generation;
    char note[64];
    bool success;
} request_t;

bool kimi_settings_valid(const kimi_settings_t *s)
{
    if (!s || !memchr(s->token, 0, sizeof(s->token))) return false;
    for (const char *p = s->token; *p; p++) if ((unsigned char)*p <= 32 || (unsigned char)*p > 126) return false;
    return true;
}
esp_err_t kimi_settings_load(kimi_settings_t *out)
{
    memset(out, 0, sizeof(*out));
    nvs_handle_t h;
    esp_err_t e = nvs_open("kimi", NVS_READONLY, &h);
    if (e == ESP_OK) {
        size_t size = sizeof(*out);
        e = nvs_get_blob(h, "token_c1", out, &size);
        nvs_close(h);
        if (e == ESP_OK && size == sizeof(*out) && kimi_settings_valid(out)) return ESP_OK;
    }
    memset(out, 0, sizeof(*out));
    /* Saved empty token deliberately overrides the optional provisioning header. */
    _Static_assert(sizeof(KIMI_INITIAL_TOKEN) <= sizeof(out->token), "Kimi token exceeds KIMI_TOKEN_MAX");
    snprintf(out->token, sizeof(out->token), "%s", KIMI_INITIAL_TOKEN);
    if (!kimi_settings_valid(out)) memset(out, 0, sizeof(*out));
    return e == ESP_OK ? ESP_ERR_INVALID_ARG : e;
}
esp_err_t kimi_settings_save(const kimi_settings_t *settings)
{
    if (!kimi_settings_valid(settings)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h;
    esp_err_t e = nvs_open("kimi", NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, "token_c1", settings, sizeof(*settings));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}
static bool parse(const char *json, void *context) { return kimi_usage_parse(json, context); }
static void fetch(request_t *r)
{
    char *auth = malloc(KIMI_TOKEN_MAX + 8);
    if (!auth) { strcpy(r->note, "Not enough memory"); return; }
    snprintf(auth, KIMI_TOKEN_MAX + 8, "Bearer %s", r->settings.token);
    const usage_http_header_t headers[] = { {"Authorization", auth}, {"Content-Type", "application/json"}, {"Accept", "application/json"} };
    const usage_http_request_t request = {
        .url = "https://www.kimi.com/apiv2/kimi.gateway.billing.v1.BillingService/GetUsages", .body = "{\"scope\":[\"FEATURE_CODING\"]}",
        .headers = headers, .header_count = sizeof(headers) / sizeof(*headers),
    };
    r->success = usage_http_fetch(&request, parse, &r->usage, r->note, sizeof(r->note));
    memset(auth, 0, KIMI_TOKEN_MAX + 8); free(auth);
}
static void worker(void *arg)
{
    request_t *r = arg;
    fetch(r);
    xSemaphoreTake(lock, portMAX_DELAY);
    running = false;
    status.busy = false;
    if (r->generation == generation) {
        if (r->success) { status.usage = r->usage; status.has_data = true; }
        status.stale = !r->success && status.has_data;
        snprintf(status.note, sizeof(status.note), "%s", r->note);
    }
    xSemaphoreGive(lock);
    memset(&r->settings, 0, sizeof(r->settings));
    free(r);
    vTaskDelete(NULL);
}
bool kimi_client_refresh(const kimi_settings_t *settings)
{
    if (!kimi_settings_valid(settings) || !settings->token[0]) return false;
    if (!lock) lock = xSemaphoreCreateMutex();
    if (!lock) return false;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (running) { xSemaphoreGive(lock); return false; }
    request_t *r = calloc(1, sizeof(*r));
    if (!r) { xSemaphoreGive(lock); return false; }
    r->settings = *settings; r->generation = generation;
    running = true; status.busy = true;
    strcpy(status.note, "Refreshing...");
    if (xTaskCreate(worker, "kimi_usage", 8192, r, 2, NULL) != pdPASS) {
        free(r); running = false; status.busy = false;
        strcpy(status.note, "Could not start request");
        xSemaphoreGive(lock); return false;
    }
    xSemaphoreGive(lock); return true;
}
void kimi_client_snapshot(kimi_snapshot_t *out)
{
    if (!lock) { memset(out, 0, sizeof(*out)); strcpy(out->note, "Refresh to load usage"); return; }
    xSemaphoreTake(lock, portMAX_DELAY); *out = status; xSemaphoreGive(lock);
}
void kimi_client_invalidate(void)
{
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    generation++;
    memset(&status, 0, sizeof(status));
    status.busy = running;
    xSemaphoreGive(lock);
}
