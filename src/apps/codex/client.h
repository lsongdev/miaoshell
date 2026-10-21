#pragma once
#include "usage.h"
#include "esp_err.h"

#define CODEX_TOKEN_MAX 2048
#define CODEX_ACCOUNT_MAX 128
#define CODEX_REFRESH_MS 30000u

typedef struct { char token[CODEX_TOKEN_MAX + 1], account[CODEX_ACCOUNT_MAX + 1]; } codex_settings_t;
typedef struct {
    codex_usage_t usage;
    bool busy, has_data, stale;
    char note[64];
} codex_snapshot_t;

bool codex_settings_valid(const codex_settings_t *settings);
esp_err_t codex_settings_load(codex_settings_t *settings);
esp_err_t codex_settings_save(const codex_settings_t *settings);
/* UI task calls refresh/snapshot. At most one worker; no blocking HTTP on UI task. */
bool codex_client_refresh(const codex_settings_t *settings);
void codex_client_snapshot(codex_snapshot_t *out);
/* Forget cached account data after credentials change, including in-flight results. */
void codex_client_invalidate(void);
