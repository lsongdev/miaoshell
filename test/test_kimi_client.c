#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "apps/kimi/client.h"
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
static const char *response="{\"totalQuota\":{\"limit\":\"1000\",\"remaining\":\"450\",\"used\":\"550\"}}";
static kimi_settings_t stored;
static size_t stored_size;
static kimi_snapshot_t snapshot;
time_t time(time_t *out) { if (out) *out=wall_time; return wall_time; }
int64_t esp_timer_get_time(void) { return elapsed; }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return &stored; }
int xSemaphoreTake(SemaphoreHandle_t lock,uint32_t timeout) { (void)timeout; assert(lock); return 1; }
int xSemaphoreGive(SemaphoreHandle_t lock) { assert(lock); return 1; }
int xTaskCreate(void (*fn)(void *),const char *name,unsigned stack,void *arg,unsigned priority,void *handle) {
    assert(!pending && stack>=8192 && !strcmp(name,"kimi_usage")); (void)priority; (void)handle;
    if (fail_task) return 0;
    pending=fn; pending_arg=arg; return 1;
}
void vTaskDelete(void *handle) { assert(!handle); }
esp_err_t nvs_open(const char *name,int mode,nvs_handle_t *handle) {
    assert(!strcmp(name,"kimi")); (void)mode; *handle=1; return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *size) {
    assert(h==1 && !strcmp(key,"token_c1"));
    if (!stored_size) return 1;
    memcpy(out,&stored,stored_size); *size=stored_size; return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *data,size_t size) {
    assert(h==1 && !strcmp(key,"token_c1") && size==sizeof(stored));
    if (fail_save) return 1;
    memcpy(&stored,data,size); stored_size=size; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h) { assert(h==1); return ESP_OK; }
void nvs_close(nvs_handle_t h) { assert(h==1); }
esp_err_t esp_crt_bundle_attach(void *conf) { (void)conf; return ESP_OK; }
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *c) {
    assert(!strcmp(c->url,"https://www.kimi.com/apiv2/kimi.gateway.billing.v1.BillingService/GetUsages"));
    assert(c->method==HTTP_METHOD_POST && c->crt_bundle_attach==esp_crt_bundle_attach && c->disable_auto_redirect);
    config=*c; opened++; return &config;
}
esp_err_t esp_http_client_set_header(esp_http_client_handle_t client,const char *key,const char *value) {
    assert(client==&config); headers++;
    if (!strcmp(key,"Authorization")) assert(!strcmp(value,"Bearer test-token"));
    return ESP_OK;
}
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t client,const char *body,int size) {
    assert(client==&config && !strcmp(body,"{\"scope\":[\"FEATURE_CODING\"]}") && size==(int)strlen(body)); posts++; return ESP_OK;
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
    kimi_client_snapshot(&snapshot); assert(!snapshot.busy);
}
int main(void) {
    kimi_settings_t s={0};
    assert(kimi_settings_valid(&s));
    assert(kimi_settings_load(&s)!=ESP_OK && !s.token[0]);
    assert(!kimi_client_refresh(&s) && !pending);
    strcpy(s.token,"test-token"); assert(kimi_settings_save(&s)==ESP_OK);
    memset(&s,0,sizeof(s)); assert(kimi_settings_load(&s)==ESP_OK && !strcmp(s.token,"test-token"));
    fail_save=true; assert(kimi_settings_save(&s)!=ESP_OK); fail_save=false;
    strcpy(stored.token,"bad\r\nheader");
    assert(kimi_settings_load(&s)!=ESP_OK && !s.token[0]);
    memset(s.token,'a',sizeof(s.token)); assert(!kimi_settings_valid(&s));
    strcpy(s.token,"test-token");
    assert(kimi_client_refresh(&s)); kimi_client_snapshot(&snapshot); assert(snapshot.busy);
    assert(!kimi_client_refresh(&s)); finish();
    assert(snapshot.has_data && !snapshot.stale && snapshot.usage.total.used==550);
    assert(opened==1 && cleaned==1 && headers==3 && posts==1);
    http_status=401; assert(kimi_client_refresh(&s)); finish();
    assert(snapshot.stale && snapshot.has_data && strstr(snapshot.note,"401") && snapshot.usage.total.used==550);
    http_status=200; complete=false; assert(kimi_client_refresh(&s)); finish(); assert(strstr(snapshot.note,"Network/TLS")); complete=true;
    const char *valid=response;
    response="{\"error\":\"bad\"}"; assert(kimi_client_refresh(&s)); finish(); assert(snapshot.stale && strstr(snapshot.note,"Invalid"));
    static char huge[13000]; memset(huge,'x',sizeof(huge)-1); response=huge;
    assert(kimi_client_refresh(&s)); finish(); assert(strstr(snapshot.note,"too large")); response=valid;
    /* A result for a previous account must never reappear after token edits. */
    assert(kimi_client_refresh(&s)); kimi_client_invalidate(); finish();
    assert(!snapshot.has_data && !snapshot.usage.total.valid);
    fail_task=true; assert(!kimi_client_refresh(&s)); kimi_client_snapshot(&snapshot); assert(!snapshot.busy); fail_task=false;
    wall_time=0; assert(kimi_client_refresh(&s)); finish(); assert(!strcmp(snapshot.note,"Waiting for NTP"));
    wall_time=1792584000; assert(kimi_client_refresh(&s)); finish(); assert(snapshot.has_data && !snapshot.stale);
    memset(&s,0,sizeof(s)); assert(kimi_settings_save(&s)==ESP_OK);
    assert(kimi_settings_load(&s)==ESP_OK && !s.token[0]);
    assert(opened==cleaned);
    puts("Kimi worker, TLS configuration, fragmented responses, credential persistence and stale-result tests passed");
}
