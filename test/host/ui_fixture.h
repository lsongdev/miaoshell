#pragma once
/* Exercise the real shell, tinymenu, color compositor and dirty-row driver on host. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/registry.h"
#include "apps/kimi/client.h"
#include "apps/codex/client.h"
#include "apps/obd/client.h"
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/appearance.h"
#include "services/mqtt_service.h"
#include "nvs.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/hardware.h"
#include "hal/display/display.h"

/* In-memory NVS keeps persistence and failure paths in the host regression. */
static unsigned char stored[256];
static size_t stored_size;
static bool fail_save;
static obd_endpoint_t stored_obd_endpoint;
esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle) {
    if (!strcmp(name,"obd")) { *handle=2; return ESP_OK; }
    assert(!strcmp(name,"appearance")); (void)mode; *handle=1; return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *data, size_t *size) {
    if (handle==2) {
        assert(!strcmp(key,"endpoint"));
        if (!stored_obd_endpoint.port || *size < sizeof(stored_obd_endpoint)) return 1;
        memcpy(data,&stored_obd_endpoint,sizeof(stored_obd_endpoint)); *size=sizeof(stored_obd_endpoint);
        return ESP_OK;
    }
    (void)handle; assert(!strcmp(key,"style"));
    if (!stored_size || *size < stored_size) return 1;
    memcpy(data,stored,stored_size); *size=stored_size; return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, size_t size) {
    if (handle==2) {
        assert(!strcmp(key,"endpoint") && size==sizeof(stored_obd_endpoint));
        if (fail_save) return 1;
        memcpy(&stored_obd_endpoint,data,size);
        return ESP_OK;
    }
    (void)handle; assert(!strcmp(key,"style") && size<=sizeof(stored));
    if (fail_save) return 1;
    memcpy(stored,data,size); stored_size=size; return ESP_OK;
}
static uint32_t stored_brightness; /* 0: none */
esp_err_t nvs_get_u32(nvs_handle_t handle, const char *key, uint32_t *value) {
    (void)handle; assert(!strcmp(key,"brightness"));
    if (!stored_brightness) return 1;
    *value=stored_brightness; return ESP_OK;
}
esp_err_t nvs_set_u32(nvs_handle_t handle, const char *key, uint32_t value) {
    (void)handle; assert(!strcmp(key,"brightness"));
    if (fail_save) return 1;
    stored_brightness=value; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle) { (void)handle; return ESP_OK; }
void nvs_close(nvs_handle_t handle) { (void)handle; }

static uint16_t panel[LCD_WIDTH * LCD_HEIGHT];
static uint32_t now;
static shell_key_t pending = KEY_NONE;
static shell_key_t pending_extra = KEY_NONE;
static bool pending_long;
static bool held_keys[KEY_NONE];
static int entered, left, committed, about_entered;
static char result[129];
static wifi_snapshot_t service_wifi;
static unsigned scans, mqtt_connects, mqtt_publishes;
static mqtt_snapshot_t service_mqtt;
static obd_snapshot_t service_obd;
static obd_endpoint_t obd_target;
static bool obd_started, obd_online;
static obd_watch_t obd_watching;
bool obd_client_start(const obd_endpoint_t *endpoint, bool online) {
    obd_target=*endpoint;
    obd_started=true;
    obd_online=online;
    obd_watching=(obd_watch_t){0};
    service_obd=(obd_snapshot_t){.status=OBD_CONNECTING};
    return true;
}
void obd_client_stop(void) { obd_started=false; obd_watching=(obd_watch_t){0}; }
void obd_client_watch(bool online, const obd_watch_t *watch) {
    obd_online=online;
    obd_watching=watch ? *watch : (obd_watch_t){0};
}
void obd_client_snapshot(obd_snapshot_t *out) { *out=service_obd; }
static unsigned timer_alerts;
static bool alert_sounding;
static uint32_t alert_time;
void buzzer_alert(void) { timer_alerts++; alert_sounding=true; alert_time=now; }
void buzzer_alert_stop(void) { alert_sounding=false; }
void buzzer_tick(uint32_t tick) { if (tick-alert_time>=3000) alert_sounding=false; }
void mqtt_service_snapshot(mqtt_snapshot_t *out) { *out=service_mqtt; }
esp_err_t mqtt_settings_load(mqtt_settings_t *settings) {
    *settings=(mqtt_settings_t){.host="broker.example.com", .port=1883, .topic="test", .message="hello"};
    return ESP_OK;
}
bool mqtt_settings_valid(const mqtt_settings_t *settings) { return settings->host[0] && settings->port; }
esp_err_t mqtt_settings_save(const mqtt_settings_t *settings) { (void)settings; return ESP_OK; }
bool mqtt_service_connect(const mqtt_settings_t *settings) {
    assert(settings->port==1883); mqtt_connects++;
    service_mqtt=(mqtt_snapshot_t){.connected=true,.running=true,.note="Connected"}; return true;
}
bool mqtt_service_disconnect(void) {
    service_mqtt=(mqtt_snapshot_t){.note="Disconnected"}; return true;
}
bool mqtt_service_publish(const char *topic,const char *message) {
    assert(!strcmp(topic,"test") && !strcmp(message,"hello")); mqtt_publishes++;
    snprintf(service_mqtt.note,sizeof(service_mqtt.note),"Publish acknowledged"); return true;
}
static kimi_snapshot_t service_kimi;
static kimi_settings_t kimi_form;
esp_err_t kimi_settings_load(kimi_settings_t *out) { *out=kimi_form; return ESP_OK; }
bool kimi_settings_valid(const kimi_settings_t *s) { return s && strlen(s->token)<=KIMI_TOKEN_MAX; }
esp_err_t kimi_settings_save(const kimi_settings_t *s) { kimi_form=*s; return ESP_OK; }
void kimi_client_snapshot(kimi_snapshot_t *out) { *out=service_kimi; }
void kimi_client_invalidate(void) { memset(&service_kimi,0,sizeof(service_kimi)); }
bool kimi_client_refresh(const kimi_settings_t *s) { (void)s; service_kimi.busy=true; return true; }
static codex_snapshot_t service_codex;
static codex_settings_t codex_form;
esp_err_t codex_settings_load(codex_settings_t *out) { *out=codex_form; return ESP_OK; }
bool codex_settings_valid(const codex_settings_t *s) { return s && strlen(s->token)<=CODEX_TOKEN_MAX; }
esp_err_t codex_settings_save(const codex_settings_t *s) { codex_form=*s; return ESP_OK; }
void codex_client_snapshot(codex_snapshot_t *out) { *out=service_codex; }
void codex_client_invalidate(void) { memset(&service_codex,0,sizeof(service_codex)); }
bool codex_client_refresh(const codex_settings_t *s) { (void)s; service_codex.busy=true; return true; }
static const char *output_dir;
static esp_err_t panel_error;
static unsigned panel_inits;
esp_err_t lcd_panel_init(void) { panel_inits++; return panel_error; }
static int panel_brightness = -1;
void lcd_panel_set_brightness(uint8_t percent) { panel_brightness = percent; }
void lcd_panel_write_rows(int y, int rows, const uint16_t *pixels) {
    assert(y >= 0 && y + rows <= LCD_HEIGHT);
    memcpy(panel + y * LCD_WIDTH, pixels, rows * LCD_WIDTH * sizeof(*pixels));
}
uint32_t hardware_millis(void) { return now; }
void clock_update(bool online) { (void)online; }
static bool clock_ready = true;
static struct tm clock_now = {.tm_year=126, .tm_mon=9, .tm_mday=17,
                             .tm_hour=12, .tm_min=34, .tm_sec=56, .tm_wday=6};
bool clock_read(struct tm *out) { if (!clock_ready) return false; *out=clock_now; return true; }
void wifi_manager_snapshot(wifi_snapshot_t *out) { *out=service_wifi; }
bool wifi_manager_scan(void) { scans++; service_wifi.policy.scanning=true; return true; }
bool wifi_manager_join(const char *ssid, const char *password) { (void)ssid; (void)password; return true; }
bool wifi_manager_forget(void) { return true; }
void buttons_poll(uint32_t time, input_handler_t handler, void *user) {
    (void)time;
    if (pending != KEY_NONE) {
        shell_key_t key = pending;
        pending = KEY_NONE;
        if (handler) handler(key, pending_long, user);
    }
    if (pending_extra != KEY_NONE) {
        shell_key_t key = pending_extra;
        pending_extra = KEY_NONE;
        if (handler) handler(key, false, user);
    }
}
static inline void enter(void) { entered++; }
static inline void leave(void) { left++; }
static inline void empty(void) {}
#define APP(name, label) const app_t name = {.title=label, .draw=empty}
const app_t light_app = {.title="Light", .enter=enter, .leave=leave, .draw=empty};
APP(thermometer_app,"Temp"); APP(sound_app,"Sound");
APP(morse_app,"Morse"); APP(snake_app,"Snake"); APP(twenty48_app,"2048");
APP(buttons_app,"Buttons");
APP(files_app,"Files");
bool button_pressed(shell_key_t key) { return held_keys[key]; }
static inline void enter_about(void) { about_entered++; }
const app_t about_app = {.title="About", .enter=enter_about, .draw=empty};
static inline void frame(void) { now += 10; shell_tick(); }
static inline void settle(void) { for(int i=0;i<150;i++) frame(); }
static inline void key(shell_key_t key, bool hold) {
    pending=key; pending_long=hold; frame(); settle();
}
static inline void done(const char *value) {
    committed++;
    snprintf(result, sizeof(result), "%s", value);
}
static inline void snapshot(const char *name) {
    char path[512];
    snprintf(path,sizeof(path),"%s/%s.ppm",output_dir,name);
    FILE *file=fopen(path,"wb"); assert(file);
    fprintf(file,"P6\n%d %d\n255\n",LCD_WIDTH,LCD_HEIGHT);
    for (int i=0;i<LCD_WIDTH*LCD_HEIGHT;i++) {
        uint16_t c=__builtin_bswap16(panel[i]);
        unsigned char rgb[]={((c>>11)&31)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};
        fwrite(rgb,1,3,file);
    }
    fclose(file);
}
