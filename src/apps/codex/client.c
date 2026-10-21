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
#ifndef CODEX_INITIAL_TOKEN
#if __has_include("CodexConfig.h")
#include "CodexConfig.h"
#endif
#endif
#ifndef CODEX_INITIAL_TOKEN
#define CODEX_INITIAL_TOKEN ""
#endif
#ifndef CODEX_INITIAL_ACCOUNT
#define CODEX_INITIAL_ACCOUNT ""
#endif

static SemaphoreHandle_t lock;
static codex_snapshot_t status;
static bool running;
static unsigned generation;
typedef struct {
    codex_settings_t settings;
    codex_usage_t usage;
    unsigned generation;
    char note[64];
    bool success;
} request_t;

bool codex_settings_valid(const codex_settings_t *s)
{
    if (!s || !memchr(s->token, 0, sizeof(s->token)) || !memchr(s->account, 0, sizeof(s->account))) return false;
    for (const char *p = s->token; *p; p++) if ((unsigned char)*p <= 32 || (unsigned char)*p > 126) return false;
    for (const char *p = s->account; *p; p++) if ((unsigned char)*p <= 32 || (unsigned char)*p > 126) return false;
    return true;
}
esp_err_t codex_settings_load(codex_settings_t *out)
{
    memset(out, 0, sizeof(*out));
    nvs_handle_t h;
    esp_err_t e = nvs_open("codex", NVS_READONLY, &h);
    if (e == ESP_OK) {
        size_t size = sizeof(*out);
        e = nvs_get_blob(h, "form_c1", out, &size);
        nvs_close(h);
        if (e == ESP_OK && size == sizeof(*out) && codex_settings_valid(out)) return ESP_OK;
    }
    memset(out, 0, sizeof(*out));
    /* Saved empty token deliberately overrides the optional provisioning header. */
    _Static_assert(sizeof(CODEX_INITIAL_TOKEN) <= sizeof(out->token), "Codex token exceeds CODEX_TOKEN_MAX");
    snprintf(out->token, sizeof(out->token), "%s", CODEX_INITIAL_TOKEN);
    _Static_assert(sizeof(CODEX_INITIAL_ACCOUNT) <= sizeof(out->account), "Codex account exceeds CODEX_ACCOUNT_MAX");
    snprintf(out->account, sizeof(out->account), "%s", CODEX_INITIAL_ACCOUNT);
    if (!codex_settings_valid(out)) memset(out, 0, sizeof(*out));
    return e == ESP_OK ? ESP_ERR_INVALID_ARG : e;
}
esp_err_t codex_settings_save(const codex_settings_t *settings)
{
    if (!codex_settings_valid(settings)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h;
    esp_err_t e = nvs_open("codex", NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, "form_c1", settings, sizeof(*settings));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}
static bool parse(const char *json, void *context) { return codex_usage_parse(json, time(NULL), context); }
static void fetch(request_t *r)
{
    char *auth = malloc(CODEX_TOKEN_MAX + 8);
    if (!auth) { strcpy(r->note, "Not enough memory"); return; }
    snprintf(auth, CODEX_TOKEN_MAX + 8, "Bearer %s", r->settings.token);
    const usage_http_header_t headers[] = { {"Authorization", auth}, {"ChatGPT-Account-Id", r->settings.account},
        {"Accept", "application/json"}, {"Origin", "https://chatgpt.com"},
        {"Referer", "https://chatgpt.com/"}, {"User-Agent", "Mozilla/5.0"} };
    const usage_http_request_t request = {
        .url = "https://chatgpt.com/backend-api/wham/usage", .body = NULL,
        .headers = headers, .header_count = sizeof(headers) / sizeof(*headers),
    };
    r->success = usage_http_fetch(&request, parse, &r->usage, r->note, sizeof(r->note));
    memset(auth, 0, CODEX_TOKEN_MAX + 8); free(auth);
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
bool codex_client_refresh(const codex_settings_t *settings)
{
    if (!codex_settings_valid(settings) || !settings->token[0] || !settings->account[0]) return false;
    if (!lock) lock = xSemaphoreCreateMutex();
    if (!lock) return false;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (running) { xSemaphoreGive(lock); return false; }
    request_t *r = calloc(1, sizeof(*r));
    if (!r) { xSemaphoreGive(lock); return false; }
    r->settings = *settings; r->generation = generation;
    running = true; status.busy = true;
    strcpy(status.note, "Refreshing...");
    if (xTaskCreate(worker, "codex_usage", 8192, r, 2, NULL) != pdPASS) {
        free(r); running = false; status.busy = false;
        strcpy(status.note, "Could not start request");
        xSemaphoreGive(lock); return false;
    }
    xSemaphoreGive(lock); return true;
}
void codex_client_snapshot(codex_snapshot_t *out)
{
    if (!lock) { memset(out, 0, sizeof(*out)); strcpy(out->note, "Refresh to load usage"); return; }
    xSemaphoreTake(lock, portMAX_DELAY); *out = status; xSemaphoreGive(lock);
}
void codex_client_invalidate(void)
{
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    generation++;
    memset(&status, 0, sizeof(status));
    status.busy = running;
    xSemaphoreGive(lock);
}
