#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/codex/usage.h"

int main(void)
{
    codex_usage_t usage={0};
    const char *sample="{\"plan_type\":\"plus\",\"rate_limit\":{\"allowed\":true,\"primary_window\":{\"used_percent\":37,\"limit_window_seconds\":18000,\"reset_at\":1792584000},"
        "\"secondary_window\":{\"used_percent\":82.5,\"limit_window_seconds\":604800,\"reset_after_seconds\":7200}},"
        "\"code_review_rate_limit\":{\"primary_window\":{\"used_percent\":5,\"limit_window_seconds\":604800}},"
        "\"credits\":{\"unlimited\":false,\"balance\":\"12.50\"}}";
    assert(codex_usage_parse(sample,1792584000,&usage));
    assert(usage.primary.valid && usage.secondary.valid && usage.review_primary.valid && !usage.review_secondary.valid);
    assert(usage.primary.used_percent==37 && usage.secondary.used_percent==82.5);
    assert(usage.primary.reset_at==1792584000 && usage.secondary.reset_at==1792591200);
    assert(!strcmp(usage.plan,"plus") && usage.credits_valid && !strcmp(usage.credits,"12.50"));
    char period[16];
    codex_window_period(18000,period,sizeof(period)); assert(!strcmp(period,"5h"));
    codex_window_period(604800,period,sizeof(period)); assert(!strcmp(period,"7d"));
    codex_window_period(90,period,sizeof(period)); assert(!strcmp(period,"90s"));
    codex_window_period(60,period,sizeof(period)); assert(!strcmp(period,"1m"));
    codex_window_period(0,period,sizeof(period)); assert(!strcmp(period,"--"));
    codex_usage_t saved=usage;
    const char *bad[]={"{}","null","[]","{","{} junk","{\"error\":{}}",
        "{\"rate_limit\":{\"primary_window\":{\"used_percent\":-1}}}",
        "{\"rate_limit\":{\"primary_window\":{\"used_percent\":101}}}",
        "{\"rate_limit\":{\"primary_window\":{\"used_percent\":\"37\"}}}",
        "{\"credits\":{\"balance\":\"NaN\"}}","{\"credits\":{\"balance\":\"12x\"}}"};
    for (unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) {
        assert(!codex_usage_parse(bad[i],1792584000,&usage)); assert(!memcmp(&saved,&usage,sizeof(usage)));
    }
    assert(codex_usage_parse("{\"rate_limits\":{\"primary_window\":{\"used_percent\":0,\"reset_after_seconds\":10}},\"credits\":{\"balance\":0}}",0,&usage));
    assert(usage.primary.valid && usage.primary.reset_at==0 && usage.credits_valid && !strcmp(usage.credits,"0"));
    assert(codex_usage_parse("{\"rate_limit\":{\"allowed\":true,\"primary_window\":null,\"secondary_window\":null},\"credits\":{\"unlimited\":true}}",0,&usage));
    assert(!usage.primary.valid && !usage.secondary.valid && usage.unlimited_credits);
    assert(!codex_usage_parse(NULL,0,&usage) && !codex_usage_parse(sample,0,NULL));
    puts("Codex windows, nullable limits, credit balances, response validation and reset times passed");
}
