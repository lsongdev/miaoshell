#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "apps/codex/client.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "freertos/semphr.h"
#include "nvs.h"

static void (*pending)(void *);
static void *pending_arg;
static bool fail_task, fail_save, complete=true;
static int http_status=200, network_error, opened, cleaned, headers, posts;
static time_t wall_time=1792584000;
static int64_t elapsed;
static esp_http_client_config_t config;
static const char *response="{\"rate_limit\":{\"primary_window\":{\"used_percent\":55,\"limit_window_seconds\":18000}}}";
static codex_settings_t stored;
static size_t stored_size;
static codex_snapshot_t snapshot;
time_t time(time_t *out) { if (out) *out=wall_time; return wall_time; }
int64_t esp_timer_get_time(void) { return elapsed; }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return &stored; }
int xSemaphoreTake(SemaphoreHandle_t lock,uint32_t timeout) { (void)timeout; assert(lock); return 1; }
int xSemaphoreGive(SemaphoreHandle_t lock) { assert(lock); return 1; }
int xTaskCreate(void (*fn)(void *),const char *name,unsigned stack,void *arg,unsigned priority,void *handle) {
    assert(!pending && stack>=8192 && !strcmp(name,"codex_usage")); (void)priority; (void)handle;
    if (fail_task) return 0;
    pending=fn; pending_arg=arg; return 1;
}
void vTaskDelete(void *handle) { assert(!handle); }
esp_err_t nvs_open(const char *name,int mode,nvs_handle_t *handle) {
    assert(!strcmp(name,"codex")); (void)mode; *handle=1; return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *size) {
    assert(h==1 && !strcmp(key,"form_c1"));
    if (!stored_size) return 1;
    memcpy(out,&stored,stored_size); *size=stored_size; return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *data,size_t size) {
    assert(h==1 && !strcmp(key,"form_c1") && size==sizeof(stored));
    if (fail_save) return 1;
    memcpy(&stored,data,size); stored_size=size; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h) { assert(h==1); return ESP_OK; }
void nvs_close(nvs_handle_t h) { assert(h==1); }
esp_err_t esp_crt_bundle_attach(void *conf) { (void)conf; return ESP_OK; }
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *c) {
    assert(!strcmp(c->url,"https://chatgpt.com/backend-api/wham/usage"));
    assert(c->method==HTTP_METHOD_GET && c->crt_bundle_attach==esp_crt_bundle_attach && c->disable_auto_redirect);
    config=*c; opened++; return &config;
}
esp_err_t esp_http_client_set_header(esp_http_client_handle_t client,const char *key,const char *value) {
    assert(client==&config); headers++;
    if (!strcmp(key,"Authorization")) assert(!strcmp(value,"Bearer test-token"));
    if (!strcmp(key,"ChatGPT-Account-Id")) assert(!strcmp(value,"test-account"));
    return ESP_OK;
}
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t client,const char *body,int size) {
    (void)client; (void)body; (void)size; posts++; assert(!"Codex must use GET"); return ESP_FAIL;
}
esp_err_t esp_http_client_perform(esp_http_client_handle_t client) {
    /* Deliberately fragmented, as for chunked HTTP; overflow remains bounded. */
    size_t length=strlen(response);
    for (size_t i=0;i<length;i+=7) {
        esp_http_client_event_t event={.client=client,.event_id=HTTP_EVENT_ON_DATA,
            .data=(void *)(response+i),.data_len=(int)(length-i<7 ? length-i : 7),.user_data=config.user_data};
        if (config.event_handler(&event)!=ESP_OK) return ESP_FAIL;
    }
    return network_error;
}
int esp_http_client_get_status_code(esp_http_client_handle_t client) { assert(client==&config); return http_status; }
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t client) { assert(client==&config); return complete; }
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t client) { assert(client==&config); cleaned++; return ESP_OK; }
static void finish(void) {
    assert(pending); void (*fn)(void *)=pending; void *arg=pending_arg; pending=NULL; fn(arg);
    codex_client_snapshot(&snapshot); assert(!snapshot.busy);
}
int main(void) {
    codex_settings_t s={0};
    assert(codex_settings_valid(&s));
    assert(codex_settings_load(&s)!=ESP_OK && !s.token[0]);
    assert(!codex_client_refresh(&s) && !pending);
    strcpy(s.token,"test-token"); strcpy(s.account,"test-account"); assert(codex_settings_save(&s)==ESP_OK);
    memset(&s,0,sizeof(s)); assert(codex_settings_load(&s)==ESP_OK && !strcmp(s.token,"test-token"));
    fail_save=true; assert(codex_settings_save(&s)!=ESP_OK); fail_save=false;
    strcpy(stored.token,"bad\r\nheader");
    assert(codex_settings_load(&s)!=ESP_OK && !s.token[0]);
    memset(s.token,'a',sizeof(s.token)); assert(!codex_settings_valid(&s));
    strcpy(s.token,"test-token"); strcpy(s.account,"test-account");
    s.account[0]=0; assert(!codex_client_refresh(&s)); strcpy(s.account,"test-account");
    assert(codex_client_refresh(&s)); codex_client_snapshot(&snapshot); assert(snapshot.busy);
    assert(!codex_client_refresh(&s)); finish();
    assert(snapshot.has_data && !snapshot.stale && snapshot.usage.primary.used_percent==55);
    assert(opened==1 && cleaned==1 && headers==6 && posts==0);
    http_status=401; assert(codex_client_refresh(&s)); finish();
    assert(snapshot.stale && snapshot.has_data && strstr(snapshot.note,"401") && snapshot.usage.primary.used_percent==55);
    http_status=200; complete=false; assert(codex_client_refresh(&s)); finish(); assert(strstr(snapshot.note,"Network/TLS")); complete=true;
    const char *valid=response;
    response="{\"error\":\"bad\"}"; assert(codex_client_refresh(&s)); finish(); assert(snapshot.stale && strstr(snapshot.note,"Invalid"));
    static char huge[13000]; memset(huge,'x',sizeof(huge)-1); response=huge;
    assert(codex_client_refresh(&s)); finish(); assert(strstr(snapshot.note,"too large")); response=valid;
    /* A result for a previous account must never reappear after token edits. */
    assert(codex_client_refresh(&s)); codex_client_invalidate(); finish();
    assert(!snapshot.has_data && !snapshot.usage.primary.valid);
    fail_task=true; assert(!codex_client_refresh(&s)); codex_client_snapshot(&snapshot); assert(!snapshot.busy); fail_task=false;
    wall_time=0; assert(codex_client_refresh(&s)); finish(); assert(!strcmp(snapshot.note,"Waiting for NTP"));
    wall_time=1792584000; assert(codex_client_refresh(&s)); finish(); assert(snapshot.has_data && !snapshot.stale);
    memset(&s,0,sizeof(s)); assert(codex_settings_save(&s)==ESP_OK);
    assert(codex_settings_load(&s)==ESP_OK && !s.token[0]);
    assert(opened==cleaned);
    puts("Codex worker, TLS configuration, fragmented responses, credential persistence and stale-result tests passed");
}
