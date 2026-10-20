/* Exercise the real shell, tinymenu, color compositor and dirty-row driver on host. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/shell.h"
#include "ui/app.h"
#include "ui/appearance.h"
#include "services/mqtt_service.h"
#include "nvs.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/hardware.h"
#include "hal/display.h"

/* In-memory NVS keeps persistence and failure paths in the host regression. */
static unsigned char stored[256];
static size_t stored_size;
static bool fail_save;
esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle) {
    assert(!strcmp(name,"appearance")); (void)mode; *handle=1; return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *data, size_t *size) {
    (void)handle; assert(!strcmp(key,"style"));
    if (!stored_size || *size < stored_size) return 1;
    memcpy(data,stored,stored_size); *size=stored_size; return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, size_t size) {
    (void)handle; assert(!strcmp(key,"style") && size<=sizeof(stored));
    if (fail_save) return 1;
    memcpy(stored,data,size); stored_size=size; return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle) { (void)handle; return ESP_OK; }
void nvs_close(nvs_handle_t handle) { (void)handle; }

static uint16_t panel[LCD_WIDTH * LCD_HEIGHT];
static uint32_t now;
static shell_key_t pending = KEY_NONE;
static bool pending_long;
static bool held_keys[KEY_NONE];
static int entered, left, committed, about_entered;
static char result[129];
static wifi_snapshot_t service_wifi;
static unsigned scans, mqtt_connects, mqtt_publishes;
static mqtt_snapshot_t service_mqtt;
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
static const char *output_dir;
esp_err_t lcd_panel_init(void) { return ESP_OK; }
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
bool clock_text(char out[6]) {
    if (!clock_ready) { out[0]=0; return false; }
    strftime(out,6,"%H:%M",&clock_now); return true;
}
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
}
static void enter(void) { entered++; }
static void leave(void) { left++; }
static void empty(void) {}
#define APP(name, label) const app_t name = {.title=label, .draw=empty}
const app_t light_app = {.title="Light", .enter=enter, .leave=leave, .draw=empty};
APP(thermometer_app,"Temp"); APP(sound_app,"Sound");
APP(morse_app,"Morse"); APP(snake_app,"Snake"); APP(twenty48_app,"2048");
APP(buttons_app,"Buttons");
APP(files_app,"Files");
bool button_pressed(shell_key_t key) { return held_keys[key]; }
static bool game_mode, pause_game;
static unsigned game_inputs, game_ticks, game_leaves;
static bool game_active(void) { return game_mode; }
static void game_tick(uint32_t time) {
    (void)time; game_ticks++;
    if (pause_game) { game_mode=false; pause_game=false; }
}
static bool game_input(shell_key_t key) { (void)key; game_inputs++; return true; }
static void game_leave(void) { game_leaves++; }
static void game_draw(void) {
    display_fill_rect(0, game_mode ? 0 : 16, LCD_WIDTH, game_mode ? LCD_HEIGHT : LCD_HEIGHT-16, COLOR_ACCENT);
}
static const app_t test_game = {
    .title="Test NES", .tick=game_tick, .input=game_input,
    .leave=game_leave, .draw=game_draw, .gameplay=game_active,
};
static void enter_about(void) { about_entered++; }
const app_t about_app = {.title="About", .enter=enter_about, .draw=empty};
static void frame(void) { now += 10; shell_tick(); }
static void settle(void) { for(int i=0;i<150;i++) frame(); }
static void key(shell_key_t key, bool hold) {
    pending=key; pending_long=hold; frame(); settle();
}
static void done(const char *value) {
    committed++;
    snprintf(result, sizeof(result), "%s", value);
}
static void chained(const char *value) {
    done(value);
    shell_edit("Password", "", 63, done);
}
static void snapshot(const char *name) {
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
int main(int argc, char **argv) {
    assert(argc==2); output_dir=argv[1];
    service_wifi.policy.state=NET_ONLINE;
    snprintf(service_wifi.active_ssid,sizeof(service_wifi.active_ssid),"Home Wi-Fi");
    snprintf(service_wifi.saved_ssid,sizeof(service_wifi.saved_ssid),"Home Wi-Fi");
    snprintf(service_wifi.ip,sizeof(service_wifi.ip),"192.168.1.42");
    assert(display_init()==ESP_OK);
    shell_init(); settle();
    snapshot("home");
    /* Scroll to the end, back to the first item and enter. */
    key(KEY_UP,false); key(KEY_DOWN,false); key(KEY_RIGHT,false); key(KEY_A,false);
    assert(entered==1);
    shell_edit("Name", "", 3, chained); settle();
    key(KEY_A,false); /* insert a */
    key(KEY_UP,false); key(KEY_LEFT,false); /* wrap to controls, then OK */
    key(KEY_A,false);
    assert(committed==1 && !strcmp(result,"a"));
    /* A completion opened the password editor; short B cancels just that editor. */
    key(KEY_B,false); assert(left==0 && committed==1);
    shell_edit("Password", "alpha", 63, done); settle();
    uint16_t first[sizeof(panel)/sizeof(panel[0])]; memcpy(first,panel,sizeof(panel));
    snapshot("password");
    shell_edit("Password", "bravo", 63, done); settle();
    assert(memcmp(first,panel,sizeof(panel))); /* Passwords are shown as plain text. */
    /* Discard changed text with B, without closing the app or committing. */
    key(KEY_A,false); key(KEY_B,false); assert(left==0 && committed==1);
    /* Long B exits an editor and its app in one action. */
    shell_edit("Name", "draft", 10, done);
    key(KEY_B,true); assert(left==1 && committed==1);
    key(KEY_A,false); assert(entered==2);
    key(KEY_B,false); assert(left==2);
    /* Dynamic menus shrinking below the prior selection must render safely. */
    static tm_option options[12];
    for (int i=0;i<12;i++) options[i]=(tm_option){.text="Network",.kind=TM_OPTION_INT,.val=i};
    ui_menu(16,112,12,11,options);
    ui_menu(16,112,1,0,options);
    /* Wi-Fi is first and About remains last. */
    key(KEY_LEFT,false); key(KEY_LEFT,false); key(KEY_A,false); assert(about_entered==1);
    key(KEY_B,false); key(KEY_RIGHT,false); key(KEY_A,false); /* Home -> Wi-Fi */
    assert(entered==2 && scans==0);
    snapshot("wifi-overview");
    key(KEY_DOWN,false); key(KEY_A,false); assert(scans==1);
    service_wifi.networks[0]=(wifi_network_t){.ssid="Home Wi-Fi", .rssi=-42, .secured=true, .personal=true};
    service_wifi.networks[1]=(wifi_network_t){.ssid="Guest", .rssi=-67, .personal=true};
    service_wifi.count=2; service_wifi.policy.scanning=false; service_wifi.scan_revision++;
    settle(); snapshot("wifi-results");
    key(KEY_B,false); assert(left==2); /* Wi-Fi -> home */
    for (int i=0;i<7;i++) key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> MQTT */
    snapshot("mqtt-setup");
    for(int i=0;i<4;i++) key(KEY_DOWN,false);
    key(KEY_A,false); assert(mqtt_connects==1);
    snapshot("mqtt-session");
    key(KEY_DOWN,false); key(KEY_DOWN,false); key(KEY_A,false);
    assert(mqtt_publishes==1); snapshot("mqtt-ack");
    key(KEY_DOWN,false); key(KEY_A,false); assert(!service_mqtt.connected);
    key(KEY_B,false); key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> Clock */
    snapshot("clock");
    uint16_t clock_panel[sizeof(panel)/sizeof(panel[0])];
    memcpy(clock_panel,panel,sizeof(panel));
    clock_now.tm_sec++; settle();
    assert(memcmp(clock_panel,panel,sizeof(panel))); /* Seconds update live. */
    clock_now.tm_sec--; service_wifi.policy.state=NET_IDLE; settle();
    const size_t content_offset=LCD_WIDTH*UI_STATUS_H;
    const size_t content_bytes=sizeof(panel)-content_offset*sizeof(panel[0]);
    assert(!memcmp(clock_panel+content_offset,panel+content_offset,content_bytes));
    clock_ready=false; settle(); snapshot("clock-offline");
    assert(memcmp(clock_panel+content_offset,panel+content_offset,content_bytes));
    memcpy(clock_panel,panel,sizeof(panel));
    service_wifi.policy.state=NET_ONLINE; settle(); snapshot("clock-syncing");
    assert(memcmp(clock_panel+content_offset,panel+content_offset,content_bytes));
    clock_ready=true;
    clock_now.tm_hour=23; clock_now.tm_min=59; clock_now.tm_sec=59;
    settle(); memcpy(clock_panel,panel,sizeof(panel));
    clock_now.tm_mday=18; clock_now.tm_wday=0;
    clock_now.tm_hour=0; clock_now.tm_min=0; clock_now.tm_sec=0; settle();
    assert(memcmp(clock_panel+LCD_WIDTH*30,panel+LCD_WIDTH*30,LCD_WIDTH*8*sizeof(panel[0])));
    assert(memcmp(clock_panel+LCD_WIDTH*87,panel+LCD_WIDTH*87,LCD_WIDTH*8*sizeof(panel[0])));
    snapshot("clock-midnight");
    key(KEY_B,false); key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> Timer */
    snapshot("timer-ready");
    key(KEY_UP,false); key(KEY_A,false); /* Duration picker, initially 300 seconds. */
    key(KEY_LEFT,false); key(KEY_UP,false); /* Tens: 300 -> 310. */
    key(KEY_LEFT,false); /* Hundreds: 310 -> 10. */
    key(KEY_DOWN,false); key(KEY_DOWN,false); key(KEY_DOWN,false);
    snapshot("timer-duration");
    key(KEY_A,false); /* Save ten seconds. */
    key(KEY_DOWN,false); key(KEY_A,false); /* Start. */
    assert(timer_alerts==0);
    snapshot("timer-running");
    key(KEY_A,false); /* Pause. */
    uint16_t timer_panel[sizeof(panel)/sizeof(panel[0])];
    memcpy(timer_panel,panel,sizeof(panel));
    now+=100000; frame();
    assert(!memcmp(timer_panel,panel,sizeof(panel)) && timer_alerts==0);
    snapshot("timer-paused");
    key(KEY_A,false); /* Resume. */
    key(KEY_B,false); /* Countdown continues on the home screen. */
    now+=10000; frame();
    assert(timer_alerts==1 && alert_sounding);
    now+=4000; frame(); assert(timer_alerts==1 && !alert_sounding);
    key(KEY_A,false); /* Reopen Timer after expiration. */
    snapshot("timer-finished");
    key(KEY_DOWN,false); key(KEY_A,false); /* Reset. */
    assert(timer_alerts==1 && !alert_sounding);
    key(KEY_UP,false); key(KEY_UP,false); /* Duration row. */
    memcpy(timer_panel,panel,sizeof(panel));
    key(KEY_A,false); key(KEY_UP,false); key(KEY_B,false); /* Cancel edit. */
    assert(!memcmp(timer_panel,panel,sizeof(panel)));
    key(KEY_B,false); key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> Stopwatch */
    snapshot("stopwatch-ready");
    key(KEY_A,false); /* Start. */
    snapshot("stopwatch-running");
    key(KEY_A,false); /* Pause. */
    uint16_t watch_panel[sizeof(panel)/sizeof(panel[0])];
    memcpy(watch_panel,panel,sizeof(panel));
    now+=100000; frame(); assert(!memcmp(watch_panel,panel,sizeof(panel)));
    snapshot("stopwatch-paused");
    key(KEY_A,false); key(KEY_B,false); /* Resume, then leave. */
    now+=10000; frame();
    key(KEY_A,false); /* Reopen: elapsed time advanced in the background. */
    assert(memcmp(watch_panel+LCD_WIDTH*28,panel+LCD_WIDTH*28,LCD_WIDTH*24*sizeof(panel[0])));
    snapshot("stopwatch-background");
    memcpy(watch_panel,panel,sizeof(panel));
    key(KEY_B,false); key(KEY_LEFT,false); key(KEY_A,false); /* Open Timer. */
    key(KEY_A,false); key(KEY_B,false); /* Start countdown; stopwatch also keeps running. */
    key(KEY_RIGHT,false); key(KEY_A,false); /* Return to Stopwatch. */
    now+=10000; frame();
    assert(timer_alerts==2);
    assert(memcmp(watch_panel+LCD_WIDTH*28,panel+LCD_WIDTH*28,LCD_WIDTH*24*sizeof(panel[0])));
    key(KEY_A,false); /* Pause stopwatch. */
    key(KEY_DOWN,false); key(KEY_A,false); /* Reset. */
    memcpy(watch_panel,panel,sizeof(panel));
    now+=10000; frame(); assert(!memcmp(watch_panel,panel,sizeof(panel)) && timer_alerts==2);
    snapshot("stopwatch-reset");
    key(KEY_B,false); key(KEY_RIGHT,false); key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> Settings, after Files and before About */
    snapshot("appearance");
    key(KEY_A,false); /* First row: Animate off */
    assert(!appearance_params()->style.animate && stored_size && stored[0]==2);
    key(KEY_DOWN,false); key(KEY_A,false); /* Home as, above Pages */
    key(KEY_DOWN,false); key(KEY_A,false); /* Tile -> Grid */
    assert(appearance_home_layout()==TM_MENU_GRID);
    key(KEY_DOWN,false); key(KEY_A,false); /* Pages choice */
    key(KEY_UP,false); key(KEY_A,false); /* Cascade -> Slide */
    assert(appearance_params()->style.transition==TM_TRANSITION_SLIDE);
    key(KEY_DOWN,false); key(KEY_A,false); /* Highlight */
    key(KEY_DOWN,false); key(KEY_A,false);
    assert(appearance_params()->style.highlight==TM_HIGHLIGHT_FRAME);
    key(KEY_DOWN,false); key(KEY_A,false); /* Rounded off */
    assert(appearance_params()->style.radius==0);
    key(KEY_DOWN,false); key(KEY_A,false); /* Full row off */
    assert(appearance_params()->style.highlight_width==TM_HIGHLIGHT_FIT_TEXT);
    key(KEY_DOWN,false); key(KEY_A,false); /* Wrap off */
    assert(ui_menu_move(0,5,-1)==0 && ui_menu_move(4,5,1)==4);
    key(KEY_DOWN,false); key(KEY_A,false); /* Popup dim */
    key(KEY_DOWN,false); key(KEY_A,false); /* Half -> Dark */
    assert(appearance_params()->winbgblur_param[TM_POPUP_BLUR_VALUE]==TM_BLUR_3);
    key(KEY_DOWN,false); key(KEY_A,false); /* Motion */
    key(KEY_RIGHT,false); key(KEY_A,false);
    assert(appearance_params()->ani_param[TM_ANI_INDICATOR]==175);
    tm_ui_params saved=*appearance_params();
    appearance_load(); /* Simulated restart. */
    assert(appearance_home_layout()==TM_MENU_GRID);
    assert(!memcmp(&saved,appearance_params(),sizeof(saved)));
    key(KEY_B,false); /* Settings -> home */
    snapshot("home-grid");
    assert(appearance_save(&saved,TM_MENU_ICON_LIST)); settle();
    snapshot("home-list");
    assert(appearance_save(&saved,TM_MENU_TILE)); settle();
    uint8_t test_buffer[LCD_WIDTH * 112 / 8];
    tm_ui test_context;
    ui_context_init(&test_context,test_buffer,112);
    assert(!memcmp(&test_context.params,appearance_params(),sizeof(test_context.params)));
    /* Classic/default presets and failed writes retain usable live settings. */
    settings_app.enter();
    for(int i=0;i<150;i++) { now+=10; settings_app.draw(); }
    for(int i=0;i<9;i++) { settings_app.input(KEY_DOWN); now+=10; settings_app.draw(); }
    settings_app.input(KEY_A); settings_app.draw();
    assert(!appearance_params()->style.animate && appearance_params()->style.radius==0);
    settings_app.input(KEY_DOWN); settings_app.draw();
    settings_app.input(KEY_A); settings_app.draw();
    assert(appearance_params()->style.animate && appearance_params()->style.radius==255);
    fail_save=true;
    saved=*appearance_params(); saved.style.highlight=TM_HIGHLIGHT_CORNERS;
    assert(!appearance_save(&saved,TM_MENU_TILE));
    assert(appearance_params()->style.highlight==TM_HIGHLIGHT_CORNERS);
    fail_save=false;
    stored[0]=255; appearance_load(); /* Invalid version falls back to defaults. */
    assert(appearance_home_layout()==TM_MENU_TILE && appearance_params()->style.highlight==TM_HIGHLIGHT_FILL);
    /* Games own the whole screen and held keys. Long B events and the A+B
       release must never escape into shell navigation or the pause menu. */
    game_mode=true; shell_open_app(&test_game); shell_notify("Hidden in gameplay"); frame();
    assert(game_ticks && !game_inputs && !game_leaves);
    for (size_t i=0;i<sizeof(panel)/sizeof(panel[0]);i++)
        assert(panel[i]==__builtin_bswap16(COLOR_ACCENT));
    held_keys[KEY_B]=true; pending=KEY_B; pending_long=true; frame();
    assert(!game_inputs && !game_leaves && game_mode);
    held_keys[KEY_A]=true; pause_game=true; frame(); assert(!game_mode);
    memset(held_keys,0,sizeof(held_keys)); pending=KEY_B; pending_long=false; frame();
    assert(!game_inputs && !game_leaves); /* Release event was drained. */
    pending=KEY_A; frame(); assert(game_inputs==1);
    shell_close_app(); assert(game_leaves==1);
    puts("Shell navigation, editing, appearance, persistence and rendering tests passed");
    return 0;
}
