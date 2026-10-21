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
static bool number(const cJSON *node, double *out)
{
    double n;
    if (cJSON_IsNumber(node)) n = node->valuedouble;
    else if (cJSON_IsString(node) && node->valuestring[0]) {
        char *end;
        n = strtod(node->valuestring, &end);
        if (*end) return false;
    } else return false;
    if (!isfinite(n) || n < 0 || n > 9e15) return false;
    *out = n;
    return true;
}
/* Gregorian civil date -> days since 1970-01-01. Avoid mktime: shell's TZ is UTC+8. */
static int64_t civil_days(int year, unsigned month, unsigned day)
{
    year -= month <= 2;
    int era = year / 400;
    unsigned yoe = year - era * 400;
    unsigned doy = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    return era * 146097LL + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
static int64_t reset_time(const cJSON *node)
{
    if (!cJSON_IsString(node)) return 0;
    const char *s = node->valuestring;
    int year, month, day, hour, minute, second, n = 0;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d%n", &year, &month, &day, &hour, &minute, &second, &n) != 6)
        return 0;
    if (year < 1970 || year > 9999 || month < 1 || month > 12 || day < 1 || hour < 0 ||
        hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return 0;
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (day > days[month - 1] + (month == 2 && leap)) return 0;
    const char *zone = s + n;
    if (*zone == '.') {
        zone++;
        if (*zone < '0' || *zone > '9') return 0;
        while (*zone >= '0' && *zone <= '9') zone++;
    }
    int offset = 0;
    if (!strcmp(zone, "Z")) { /* UTC */ }
    else if ((*zone == '+' || *zone == '-') && strlen(zone) == 6) {
        int zh, zm, consumed = 0;
        if (sscanf(zone + 1, "%2d:%2d%n", &zh, &zm, &consumed) != 2 || consumed != 5 ||
            zh < 0 || zh > 23 || zm < 0 || zm > 59) return 0;
        offset = (zh * 60 + zm) * 60 * (*zone == '+' ? 1 : -1);
    } else return 0;
    return civil_days(year, month, day) * 86400 + hour * 3600 + minute * 60 + second - offset;
}
static kimi_quota_t quota(const cJSON *node)
{
    kimi_quota_t q = {0};
    if (!number(field(node, "limit"), &q.limit) || !number(field(node, "remaining"), &q.remaining)) return q;
    if (!number(field(node, "used"), &q.used)) {
        if (field(node, "used")) return q;
        q.used = fmax(0, q.limit - q.remaining);
    }
    q.reset_at = reset_time(field(node, "resetTime"));
    q.valid = true;
    return q;
}
bool kimi_usage_parse(const char *json, kimi_usage_t *out)
{
    if (!json || !out) return false;
    cJSON *root = cJSON_ParseWithOpts(json, NULL, true);
    if (!root) return false;
    const cJSON *status = field(field(root, "base_resp"), "status_code");
    const cJSON *code = field(root, "code");
    double value;
    bool error = field(root, "error") || cJSON_IsFalse(field(root, "success")) ||
        (status && (!number(status, &value) || value != 0)) ||
        (code && (!number(code, &value) || (value != 0 && value != 200)));
    kimi_usage_t next = {.total = quota(field(root, "totalQuota"))};
    const cJSON *usages = field(root, "usages");
    const cJSON *scope = NULL;
    if (cJSON_IsArray(usages)) {
        for (const cJSON *entry = usages->child; entry; entry = entry->next) {
            const cJSON *name = field(entry, "scope");
            if (cJSON_IsString(name) && !strcmp(name->valuestring, "FEATURE_CODING")) { scope = entry; break; }
            if (!scope && !name) scope = entry; /* Original response omits scope when filtered. */
        }
    }
    next.scope = quota(field(scope, "detail"));
    next.window = quota(field(cJSON_GetArrayItem(field(scope, "limits"), 0), "detail"));
    cJSON_Delete(root);
    if (error || (!next.total.valid && !next.scope.valid && !next.window.valid)) return false;
    *out = next;
    return true;
}
int kimi_quota_percent(const kimi_quota_t *q)
{
    if (!q || !q->valid || q->limit <= 0) return 0;
    double percent = q->used / q->limit * 100;
    return percent >= 100 ? 100 : percent <= 0 ? 0 : (int)percent;
}
