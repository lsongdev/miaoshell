#include "usage.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cJSON.h>

static const cJSON *field(const cJSON *node, const char *name)
{
    return cJSON_GetObjectItemCaseSensitive(node, name);
}
static bool number(const cJSON *node, double max, double *out)
{
    if (!cJSON_IsNumber(node) || !isfinite(node->valuedouble) || node->valuedouble < 0 || node->valuedouble > max) return false;
    *out = node->valuedouble;
    return true;
}
static codex_window_t window(const cJSON *node, int64_t now)
{
    codex_window_t w = {0};
    if (!number(field(node, "used_percent"), 100, &w.used_percent)) return w;
    double n;
    if (number(field(node, "limit_window_seconds"), UINT32_MAX, &n)) w.period_seconds = (uint32_t)n;
    if (number(field(node, "reset_at"), 253402300799.0, &n)) w.reset_at = (int64_t)n;
    else if (now >= 1700000000 && now <= 253402300799LL && number(field(node, "reset_after_seconds"), UINT32_MAX, &n))
        w.reset_at = now + (int64_t)n;
    w.valid = true;
    return w;
}
static void text(const cJSON *node, char *out, size_t size)
{
    if (!cJSON_IsString(node)) return;
    snprintf(out, size, "%s", node->valuestring);
    for (char *p = out; *p; p++) if ((unsigned char)*p < 32 || (unsigned char)*p > 126) *p = '?';
}
bool codex_usage_parse(const char *json, int64_t now, codex_usage_t *out)
{
    if (!json || !out) return false;
    cJSON *root = cJSON_ParseWithOpts(json, NULL, true);
    if (!root) return false;
    if (!cJSON_IsObject(root) || field(root, "error")) { cJSON_Delete(root); return false; }
    const cJSON *rate = field(root, "rate_limit");
    if (!cJSON_IsObject(rate)) rate = field(root, "rate_limits");
    const cJSON *review = field(root, "code_review_rate_limit");
    codex_usage_t next = {
        .primary = window(field(rate, "primary_window"), now),
        .secondary = window(field(rate, "secondary_window"), now),
        .review_primary = window(field(review, "primary_window"), now),
        .review_secondary = window(field(review, "secondary_window"), now),
    };
    text(field(root, "plan_type"), next.plan, sizeof(next.plan));
    const cJSON *credits = field(root, "credits");
    next.unlimited_credits = cJSON_IsTrue(field(credits, "unlimited"));
    const cJSON *balance = field(credits, "balance");
    double value;
    if (cJSON_IsString(balance) && balance->valuestring[0]) {
        char *end;
        value = strtod(balance->valuestring, &end);
        if (!*end && isfinite(value) && value >= 0 && strlen(balance->valuestring) < sizeof(next.credits)) {
            text(balance, next.credits, sizeof(next.credits)); next.credits_valid = true;
        }
    } else if (number(balance, 9e15, &value)) {
        snprintf(next.credits, sizeof(next.credits), "%.15g", value); next.credits_valid = true;
    }
    /* Unlimited plans may legitimately have null windows and credits. */
    bool valid = next.primary.valid || next.secondary.valid || next.review_primary.valid || next.review_secondary.valid ||
        next.credits_valid || next.unlimited_credits || (cJSON_IsObject(rate) && cJSON_IsTrue(field(rate, "allowed")));
    cJSON_Delete(root);
    if (!valid) return false;
    *out = next;
    return true;
}
void codex_window_period(uint32_t seconds, char *text, size_t size)
{
    if (!seconds) snprintf(text, size, "--");
    else if (seconds % 86400 == 0) snprintf(text, size, "%lud", (unsigned long)(seconds / 86400));
    else if (seconds % 3600 == 0) snprintf(text, size, "%luh", (unsigned long)(seconds / 3600));
    else if (seconds % 60 == 0) snprintf(text, size, "%lum", (unsigned long)(seconds / 60));
    else snprintf(text, size, "%lus", (unsigned long)seconds);
}
