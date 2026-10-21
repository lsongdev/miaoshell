#include "apps/shared/usage_view.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/kimi/usage.h"

int main(void)
{
    kimi_usage_t usage = {0};
    const char *sample = "{\"totalQuota\":{\"limit\":\"1000\",\"used\":\"550\",\"remaining\":\"450\"},"
        "\"usages\":[{\"scope\":\"FEATURE_CHAT\",\"detail\":{\"limit\":9,\"remaining\":0}},"
        "{\"scope\":\"FEATURE_CODING\",\"detail\":{\"limit\":\"100\",\"remaining\":\"63\","
        "\"resetTime\":\"2026-10-21T12:00:00.123Z\"},\"limits\":[{\"detail\":{\"limit\":20,\"used\":16,"
        "\"remaining\":4,\"resetTime\":\"2026-10-21T20:00:00+08:00\"}}]}]}";
    assert(kimi_usage_parse(sample, &usage));
    assert(usage.total.valid && usage.scope.valid && usage.window.valid);
    assert(usage.scope.used == 37 && kimi_quota_percent(&usage.scope) == 37);
    assert(usage.total.remaining == 450 && kimi_quota_percent(&usage.window) == 80);
    assert(usage.scope.reset_at == 1792584000 && usage.window.reset_at == usage.scope.reset_at);
    char text[32];
    usage_reset_text(usage.scope.reset_at, usage.scope.reset_at - 59, text, sizeof(text)); assert(!strcmp(text,"59s"));
    usage_reset_text(usage.scope.reset_at, usage.scope.reset_at - 1800, text, sizeof(text)); assert(!strcmp(text,"30m"));
    usage_reset_text(usage.scope.reset_at, usage.scope.reset_at - 7200, text, sizeof(text)); assert(!strcmp(text,"2h"));
    usage_reset_text(usage.scope.reset_at, usage.scope.reset_at + 1, text, sizeof(text)); assert(!strcmp(text,"now"));
    usage_reset_text(0, usage.scope.reset_at, text, sizeof(text)); assert(!strcmp(text,"--"));
    usage_reset_text(usage.scope.reset_at, 0, text, sizeof(text)); assert(!strcmp(text,"--"));
    kimi_usage_t saved = usage;
    const char *bad[] = {"{", "{}", "[]", "null", "{\"error\":{}}", "{\"totalQuota\":{\"limit\":\"oops\",\"remaining\":0}}",
        "{\"totalQuota\":{\"limit\":1e300,\"remaining\":0}}", "{\"totalQuota\":{\"limit\":10,\"remaining\":-1}}",
        "{\"totalQuota\":{\"limit\":10,\"used\":null,\"remaining\":1}}", "{} trailing"};
    for (unsigned i = 0; i < sizeof(bad)/sizeof(*bad); i++) {
        assert(!kimi_usage_parse(bad[i], &usage)); assert(!memcmp(&usage,&saved,sizeof(usage)));
    }
    assert(!kimi_usage_parse(NULL, &usage)); assert(!kimi_usage_parse(sample, NULL));
    assert(!kimi_usage_parse("{\"base_resp\":{\"status_code\":7},\"totalQuota\":{\"limit\":10,\"remaining\":0}}", &usage));
    assert(!kimi_usage_parse("{\"code\":-1,\"totalQuota\":{\"limit\":10,\"remaining\":0}}", &usage));
    assert(kimi_usage_parse("{\"usages\":[{\"detail\":{\"limit\":\"0\",\"remaining\":\"0\"}}]}", &usage));
    assert(!usage.total.valid && usage.scope.valid && !usage.window.valid);
    assert(kimi_quota_percent(&usage.scope) == 0);
    usage.scope.limit=10; usage.scope.used=11; assert(kimi_quota_percent(&usage.scope)==100);
    const char *dates[] = {"2026-02-29T00:00:00Z", "2026-10-21T25:00:00Z", "2026-10-21T00:00:00", "2026-10-21T00:00:00junk", "2026-10-21T00:00:00+88:00"};
    for (unsigned i=0;i<sizeof(dates)/sizeof(*dates);i++) {
        char json[256];
        snprintf(json,sizeof(json),"{\"totalQuota\":{\"limit\":100,\"remaining\":50,\"resetTime\":\"%s\"}}",dates[i]);
        assert(kimi_usage_parse(json,&usage) && usage.total.valid && usage.total.reset_at==0);
    }
    puts("Kimi quotas, response errors, bounds and UTC reset countdown tests passed");
}
