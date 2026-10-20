/* Reuse the host services and compositor fixture, with a board-specific scenario. */
#define main full_size_ui_scenario
#include "test_ui.c"
#undef main
static void visible_content(void) {
    unsigned lit=0;
    for (int y=UI_STATUS_H;y<LCD_HEIGHT;y++) for (int x=0;x<LCD_WIDTH;x++)
        if (panel[y*LCD_WIDTH+x]==__builtin_bswap16(COLOR_TEXT)) lit++;
    assert(lit>20);
}
int main(int argc,char **argv) {
    assert(argc==2); output_dir=argv[1];
    service_wifi.policy.state=NET_ONLINE;
    assert(display_init()==ESP_OK);
    shell_splash(); snapshot("board-splash");
    shell_init(); settle(); visible_content(); snapshot("board-home");
    // The first Next selects MQTT on compact boards, Snake on Folotoy.
    key(KEY_DOWN,false); key(KEY_A,false); key(KEY_B,true);
    const app_t *pages[]={&wifi_app,&mqtt_app,&clock_app,&timer_app,&stopwatch_app,&settings_app};
    const char *names[]={"board-wifi","board-mqtt","board-clock","board-timer","board-stopwatch","board-settings"};
    for (unsigned i=0;i<sizeof(pages)/sizeof(pages[0]);i++) {
        shell_open_app(pages[i]); settle(); visible_content(); snapshot(names[i]);
        if (pages[i]==&timer_app) {
            key(KEY_UP,false); key(KEY_A,false); settle(); snapshot("board-duration");
            key(KEY_UP,false); key(KEY_A,false); settle();
        }
        shell_close_app();
    }
    shell_edit("Password","",63,done); settle(); snapshot("board-editor");
    key(KEY_A,false); // 'a'
#if BOARD_TWO_BUTTONS
    for (int i=0;i<44;i++) key(KEY_DOWN,false);
#else
    key(KEY_UP,false);
    for (int i=0;i<4;i++) key(KEY_RIGHT,false);
#endif
    snapshot("board-editor-save"); key(KEY_A,false);
    assert(committed==1 && !strcmp(result,"a"));
    puts("Board UI navigation, visible pages, timer editing and password entry passed");
}
