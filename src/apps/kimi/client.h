#pragma once
#include "usage.h"
#include "esp_err.h"

#define KIMI_TOKEN_MAX 2048
#define KIMI_REFRESH_MS 30000u

typedef struct { char token[KIMI_TOKEN_MAX + 1]; } kimi_settings_t;
typedef struct {
    kimi_usage_t usage;
    bool busy, has_data, stale;
    char note[64];
} kimi_snapshot_t;

bool kimi_settings_valid(const kimi_settings_t *settings);
esp_err_t kimi_settings_load(kimi_settings_t *settings);
esp_err_t kimi_settings_save(const kimi_settings_t *settings);
/* UI task calls refresh/snapshot. At most one worker; no blocking HTTP on UI task. */
bool kimi_client_refresh(const kimi_settings_t *settings);
void kimi_client_snapshot(kimi_snapshot_t *out);
/* Forget cached account data after credentials change, including in-flight results. */
void kimi_client_invalidate(void);
