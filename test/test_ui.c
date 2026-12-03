#include "host/ui_fixture.h"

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
    display_fill_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_ACCENT);
}
static const app_t test_game = {
    .title="Test NES", .tick=game_tick, .input=game_input,
    .leave=game_leave, .draw=game_draw, .fullscreen=game_active,
};

static void chained(const char *value) {
    done(value);
    shell_edit("Password", "", 63, done);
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
    key(KEY_A,false); /* type a */
    key(KEY_UP,false); key(KEY_LEFT,false); /* the d-pad: up to Aa, wrap left to OK */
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
    ui_menu(0,LCD_HEIGHT,12,11,options);
    ui_menu(0,LCD_HEIGHT,1,0,options);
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
    assert(!memcmp(clock_panel,panel,sizeof(panel)));
    clock_ready=false; settle(); snapshot("clock-offline");
    assert(memcmp(clock_panel,panel,sizeof(panel)));
    memcpy(clock_panel,panel,sizeof(panel));
    service_wifi.policy.state=NET_ONLINE; settle(); snapshot("clock-syncing");
    assert(memcmp(clock_panel,panel,sizeof(panel)));
    clock_ready=true;
    clock_now.tm_hour=23; clock_now.tm_min=59; clock_now.tm_sec=59;
    settle(); memcpy(clock_panel,panel,sizeof(panel));
    clock_now.tm_mday=18; clock_now.tm_wday=0;
    clock_now.tm_hour=0; clock_now.tm_min=0; clock_now.tm_sec=0; settle();
    assert(memcmp(clock_panel+LCD_WIDTH*UI_LAYOUT_Y(30),panel+LCD_WIDTH*UI_LAYOUT_Y(30),LCD_WIDTH*8*sizeof(panel[0])));
    assert(memcmp(clock_panel+LCD_WIDTH*UI_LAYOUT_Y(87),panel+LCD_WIDTH*UI_LAYOUT_Y(87),LCD_WIDTH*8*sizeof(panel[0])));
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
    assert(memcmp(watch_panel+LCD_WIDTH*UI_LAYOUT_Y(28),panel+LCD_WIDTH*UI_LAYOUT_Y(28),LCD_WIDTH*24*sizeof(panel[0])));
    snapshot("stopwatch-background");
    memcpy(watch_panel,panel,sizeof(panel));
    key(KEY_B,false); key(KEY_LEFT,false); key(KEY_A,false); /* Open Timer. */
    key(KEY_A,false); key(KEY_B,false); /* Start countdown; stopwatch also keeps running. */
    key(KEY_RIGHT,false); key(KEY_A,false); /* Return to Stopwatch. */
    now+=10000; frame();
    assert(timer_alerts==2);
    assert(memcmp(watch_panel+LCD_WIDTH*UI_LAYOUT_Y(28),panel+LCD_WIDTH*UI_LAYOUT_Y(28),LCD_WIDTH*24*sizeof(panel[0])));
    key(KEY_A,false); /* Pause stopwatch. */
    key(KEY_DOWN,false); key(KEY_A,false); /* Reset. */
    memcpy(watch_panel,panel,sizeof(panel));
    now+=10000; frame(); assert(!memcmp(watch_panel,panel,sizeof(panel)) && timer_alerts==2);
    snapshot("stopwatch-reset");
    key(KEY_B,false); key(KEY_RIGHT,false); key(KEY_RIGHT,false);
    key(KEY_RIGHT,false);
    key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> OBD */
    snapshot("obd-default-setup");
    key(KEY_DOWN,false); key(KEY_DOWN,false);
    key(KEY_A,false); /* Connect with the simulator defaults. */
    assert(obd_started && !strcmp(obd_target.host,"192.168.2.111") && obd_target.port==35000);
    snapshot("obd-connecting");
    key(KEY_UP,false); key(KEY_A,false); /* Cancel remains selected while connecting. */
    assert(!obd_started);
    key(KEY_UP,false); key(KEY_UP,false);
    key(KEY_A,false); /* Edit the adapter host. */
    key(KEY_A,false); /* Append 'a'. */
    key(KEY_UP,false); key(KEY_LEFT,false); key(KEY_A,false);
    assert(!strcmp(stored_obd_endpoint.host,"192.168.2.111a") && stored_obd_endpoint.port==35000);
    key(KEY_B,false); key(KEY_RIGHT,false);
    key(KEY_A,false); /* Home -> Settings */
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
    uint8_t test_buffer[LCD_WIDTH * ((LCD_HEIGHT + 7) / 8)];
    tm_ui test_context;
    ui_context_init(&test_context,test_buffer,LCD_HEIGHT);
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
    shell_home();
    /* Existing field limits still apply; long OAuth tokens must survive editing. */
    static char long_token[2049];
    memset(long_token, 'a', sizeof(long_token)-1);
    shell_edit("Kimi token",long_token,sizeof(long_token)-1,NULL);
    settle(); snapshot("kimi-token-editor"); key(KEY_B,false);
    service_kimi=(kimi_snapshot_t){.has_data=true,.note="Updated",.usage={
        .scope={.valid=true,.limit=100,.remaining=63,.used=37},
        .window={.valid=true,.limit=20,.remaining=4,.used=16},
        .total={.valid=true,.limit=1000,.remaining=450,.used=550}}};
    assert(shell_open_app(&kimi_app)); settle(); snapshot("kimi-usage");
    key(KEY_DOWN,false); key(KEY_A,false); /* Token -> Coding, then detail. */
    snapshot("kimi-quota");
    key(KEY_B,true);
    service_codex=(codex_snapshot_t){.has_data=true,.note="Updated",.usage={
        .plan="plus",.credits="12.50",.credits_valid=true,
        .primary={.valid=true,.used_percent=37,.period_seconds=18000},
        .secondary={.valid=true,.used_percent=82,.period_seconds=604800}}};
    assert(shell_open_app(&codex_app)); settle();
    key(KEY_DOWN,false); key(KEY_DOWN,false); snapshot("codex-usage"); key(KEY_A,false); /* Token -> Account -> Primary. */
    snapshot("codex-window"); key(KEY_B,true);
    puts("Shell navigation, editing, appearance, persistence and rendering tests passed");
    return 0;
}
