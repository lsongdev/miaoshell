#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Quota values in the Kimi billing response may be JSON strings or numbers. */
typedef struct {
    double limit, used, remaining;
    int64_t reset_at; /* UTC Unix seconds, zero when unavailable. */
    bool valid;
} kimi_quota_t;
typedef struct { kimi_quota_t total, scope, window; } kimi_usage_t;

/* Leaves out unchanged on malformed/error responses; missing quotas stay invalid. */
bool kimi_usage_parse(const char *json, kimi_usage_t *out);
int kimi_quota_percent(const kimi_quota_t *quota);
