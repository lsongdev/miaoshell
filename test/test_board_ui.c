/* Real compositor with host services, using each board's actual configuration. */
#include "host/ui_fixture.h"
#include "apps/obd/history.h"
#include "apps/obd/obd_protocol.h"
#include "hal/display/pixel_scale.h"

/* The physical pixel expansion must match tinymenu's demo exactly, including
   striped one-pixel details, vertical duplication, and partial source rows. */
static void pixel_expansion(void) {
    uint8_t bits[] = {0x55, 0xaa, 0x0f, 0xf0};
    tm_fb fb = {.buf = bits, .w = 4, .h = 8};
    uint16_t logical[32], expected[128], expanded[130];
    tm_fb_expand16(&fb, 0, 8, 1, 0xef12, 0x3489, logical);
    for (unsigned scale = 1; scale <= 2; scale++) {
        for (int start = 0; start < 8; start++) {
            int rows = 8 - start;
            size_t length = 4 * rows * scale * scale;
            tm_fb_expand16(&fb, start, rows, scale, 0xef12, 0x3489, expected);
            expanded[0] = expanded[length + 1] = 0xdead;
            pixel_scale_rgb565(logical + start * 4, 4, rows, scale, expanded + 1);
            assert(!memcmp(expected, expanded + 1, length * sizeof(*expanded)));
            assert(expanded[0] == 0xdead && expanded[length + 1] == 0xdead);
        }
    }
}
static void visible_content(void) {
    unsigned lit=0;
    for (int y=0;y<LCD_HEIGHT;y++) for (int x=0;x<LCD_WIDTH;x++)
        if (panel[y*LCD_WIDTH+x]==__builtin_bswap16(COLOR_TEXT)) lit++;
    assert(lit>20);
}

static int watched_count(void)
{
    int count=0;
    for (int i=0; i<MetricCount; ++i) count+=obd_watch_contains(&obd_watching,i);
    return count;
}

static bool chart_pixel(int x)
{
    const int bottom=LCD_HEIGHT-DISPLAY_CHAR_HEIGHT-DEFAULT_WAVE_BOX_D_S-DEFAULT_WAVE_TEXT_D_S-2;
    for (int y=13; y<=bottom; ++y)
        if (panel[y*LCD_WIDTH+x]==__builtin_bswap16(COLOR_TEXT)) return true;
    return false;
}

static void render_speed_chart(const char *value)
{
    for (int i=0; i<4; ++i) {
        now+=100;
        display_clear(COLOR_BG);
        obd_history_draw(Speed,0,"Speed",value);
    }
    display_flush();
}

static void obd_history_gaps(void)
{
    uint32_t start=UINT32_MAX-1500;
    Reading speed={.valid=true,.value=0,.updated=start};
    int right=LCD_WIDTH-DEFAULT_WAVE_Y_AXIS_LABEL_WIDTH-3;
    int before=(59*right+59)/60;
    int baseline=LCD_HEIGHT-DISPLAY_CHAR_HEIGHT-DEFAULT_WAVE_BOX_D_S-DEFAULT_WAVE_TEXT_D_S-2;
    obd_history_reset(start);
    obd_history_update(start,NULL,Speed,&speed);
    render_speed_chart("0 km/h");
    assert(panel[baseline*LCD_WIDTH+right]==__builtin_bswap16(COLOR_TEXT));

    speed.value=40;
    speed.updated=start+1000;
    obd_history_update(speed.updated,NULL,Speed,&speed);
    render_speed_chart("40 km/h");
    assert(chart_pixel(before) && chart_pixel(right));

    /* An old reading crosses the clock rollover without filling missing seconds. */
    obd_history_update(start+3000,NULL,Speed,&speed);
    speed.value=60;
    speed.updated=start+4000;
    obd_history_update(speed.updated,NULL,Speed,&speed);
    render_speed_chart("60 km/h");
    assert(!chart_pixel(before) && chart_pixel(right));
}

int main(int argc,char **argv) {
    assert(argc==2); output_dir=argv[1];
    pixel_expansion();
#ifdef BOARD_FOLOTOY
    assert(LCD_WIDTH == 120 && LCD_HEIGHT == 160 && DISPLAY_SCALE == 2);
    assert(LCD_WIDTH * DISPLAY_SCALE == PANEL_WIDTH);
    assert(LCD_HEIGHT * DISPLAY_SCALE == PANEL_HEIGHT);
#endif
#ifdef BOARD_M5STACK_CORE
    assert(LCD_WIDTH == 160 && LCD_HEIGHT == 120 && DISPLAY_SCALE == 2);
    assert(LCD_WIDTH * DISPLAY_SCALE == PANEL_WIDTH);
    assert(LCD_HEIGHT * DISPLAY_SCALE == PANEL_HEIGHT);
    assert(BOARD_HAS_SDCARD && BOARD_HAS_BUZZER && BOARD_HAS_BRIGHTNESS && BOARD_HAS_GAMES);
    assert(!BOARD_TWO_BUTTONS && !LCD_HEIGHT_COMPACT);
#endif
    service_wifi.policy.state=NET_ONLINE;
    stored_obd_endpoint=(obd_endpoint_t){.host="192.168.0.10",.port=35000};
    assert(display_init()==ESP_OK);
    obd_history_gaps();
    shell_splash(); snapshot("board-splash");
    shell_init(); settle(); visible_content(); snapshot("board-home");
    static const app_t blank = {.title = "Blank", .draw = empty};
    assert(shell_open_app(&blank)); settle();
    for (size_t i = 0; i < sizeof(panel) / sizeof(panel[0]); i++)
        assert(panel[i] == __builtin_bswap16(COLOR_BG));
    shell_close_app(); settle();
    // The first Next selects MQTT on compact boards, Snake on Folotoy.
    key(KEY_DOWN,false); key(KEY_A,false); key(KEY_B,true);
    const app_t *pages[]={&wifi_app,&mqtt_app,&clock_app,&timer_app,&stopwatch_app,&kimi_app,&codex_app,&obd_app,&settings_app};
    const char *names[]={"board-wifi","board-mqtt","board-clock","board-timer","board-stopwatch","board-kimi","board-codex","board-obd-setup","board-settings"};
    for (unsigned i=0;i<sizeof(pages)/sizeof(pages[0]);i++) {
        shell_open_app(pages[i]);
        if (pages[i] == &codex_app) {
            service_codex=(codex_snapshot_t){.has_data=true,.note="Updated",.usage={
                .plan="plus",.credits="12.50",.credits_valid=true,
                .primary={.valid=true,.used_percent=37,.period_seconds=18000},
                .secondary={.valid=true,.used_percent=82,.period_seconds=604800}}};
            key(KEY_DOWN,false); key(KEY_DOWN,false);
        }
        settle(); visible_content(); snapshot(names[i]);
        if (pages[i] == &codex_app) {
            key(KEY_A,false); snapshot("board-codex-detail"); key(KEY_B,false);
        }
        if (pages[i] == &obd_app) {
            key(KEY_DOWN,false); key(KEY_DOWN,false);
            service_wifi.policy.state=NET_IDLE;
            key(KEY_A,false); assert(!obd_started);
            service_wifi.policy.state=NET_ONLINE;
            key(KEY_A,false); assert(obd_started && obd_online && watched_count()==0);
            assert(!strcmp(obd_target.host,stored_obd_endpoint.host) && obd_target.port==stored_obd_endpoint.port);
            service_obd.status=OBD_DISCOVERING;
            settle(); visible_content(); snapshot("board-obd-connecting");
            int monitor=obd_metric_index(0x01);
            assert(monitor>=0);
            memset(service_obd.support,OBD_SUPPORT_NO,sizeof(service_obd.support));
            service_obd.support[Speed]=OBD_SUPPORT_YES;
            service_obd.support[Coolant]=OBD_SUPPORT_YES;
            service_obd.support[monitor]=OBD_SUPPORT_YES;
            service_obd.support[Voltage]=OBD_SUPPORT_UNKNOWN;
            for (int i=10; i<28; ++i) service_obd.support[i]=OBD_SUPPORT_YES;
            service_obd.readings[Speed]=(Reading){.valid=true,.value=88,.updated=now};
            service_obd.status=OBD_READY;
            settle(); visible_content(); snapshot("board-obd-dashboard");
            assert(obd_watch_contains(&obd_watching,Speed) && obd_watch_contains(&obd_watching,monitor));
            assert(!obd_watch_contains(&obd_watching,RPM) && !obd_watch_contains(&obd_watching,Voltage));
            assert(!obd_watch_contains(&obd_watching,27));

            key(KEY_A,false); assert(watched_count()==1 && obd_watch_contains(&obd_watching,Speed));
            for (int sample=0; sample<7; ++sample) {
                now+=1000;
                service_obd.readings[Speed]=(Reading){.valid=true,.value=50+sample*6+(sample%2)*12,.updated=now};
                frame();
            }
            visible_content(); snapshot("board-obd-speed-chart");
            uint16_t fresh[sizeof(panel) / sizeof(panel[0])];
            memcpy(fresh,panel,sizeof(panel));
            now+=15000; settle();
            assert(memcmp(fresh,panel,sizeof(panel)));
            key(KEY_B,false);
            assert(watched_count()>1 && obd_watch_contains(&obd_watching,Speed));
            key(KEY_DOWN,false); key(KEY_A,false);
            assert(watched_count()==1 && obd_watch_contains(&obd_watching,Coolant));
            for (int sample=0; sample<7; ++sample) {
                now+=1000;
                service_obd.readings[Coolant]=(Reading){.valid=true,.value=-12+sample*4,.updated=now};
                frame();
            }
            snapshot("board-obd-coolant-chart");
            key(KEY_B,false); key(KEY_DOWN,false); key(KEY_A,false);
            assert(watched_count()==1 && obd_watch_contains(&obd_watching,monitor));
            service_obd.readings[monitor]=(Reading){.valid=true,.value=2,.raw={0x82,0x07},.updated=now};
            settle(); visible_content(); snapshot("board-obd-monitor-detail");
            key(KEY_B,false);
            for (int i=10; i<28; ++i) key(KEY_DOWN,false);
            assert(obd_watch_contains(&obd_watching,27) && !obd_watch_contains(&obd_watching,Speed));
            snapshot("board-obd-list-bottom");
            service_obd.status=OBD_RETRYING;
            settle(); assert(obd_started && watched_count()==0);
            key(KEY_A,false); assert(!obd_started);
        }
        if (pages[i] == &settings_app) {
            /* Brightness first: each step previews, return restores, click saves. */
            key(KEY_A,false); settle(); key(KEY_DOWN,false); settle();
            assert(panel_brightness==90 && !stored_brightness);
            snapshot("board-brightness");
            key(KEY_B,false); settle();
            assert(panel_brightness==100 && appearance_brightness()==100);
            key(KEY_A,false); settle(); key(KEY_DOWN,false); key(KEY_A,false); settle();
            assert(panel_brightness==90 && stored_brightness==90 && appearance_brightness()==90);
            appearance_load(); assert(appearance_brightness()==90);
            /* The axis must join both end caps, on portrait and landscape panels. */
            for (int item = 0; item < 12; item++) {
                for (int y = 0; y < LCD_HEIGHT; y++)
                    assert(panel[y * LCD_WIDTH + LCD_WIDTH - 2] == __builtin_bswap16(COLOR_TEXT));
                if (item < 11) key(KEY_DOWN, false);
            }
            snapshot("board-settings-bottom");
        }
        if (pages[i]==&timer_app) {
            key(KEY_UP,false); key(KEY_A,false); settle(); snapshot("board-duration");
            key(KEY_UP,false); key(KEY_A,false); settle();
        }
        shell_close_app();
    }
    shell_edit("Password","",63,done); settle(); snapshot("board-editor");
    key(KEY_A,false); // 'a'
#if BOARD_LIMITED_INPUT
    key(KEY_DOWN,false); key(KEY_A,false); // the next key, 'b'
#if !BOARD_TWO_BUTTONS
    /* A held next repeats as right: still the next key, never the row below. */
    key(KEY_RIGHT,false); key(KEY_A,false); // 'c'
#endif
    key(KEY_B,false); // done: the actions, at OK
#else
    key(KEY_UP,false); key(KEY_LEFT,false); // the d-pad: up to Aa, wrap left to OK
#endif
    snapshot("board-editor-save"); key(KEY_A,false);
#if BOARD_TWO_BUTTONS
    assert(committed==1 && !strcmp(result,"ab"));
#elif BOARD_LIMITED_INPUT
    assert(committed==1 && !strcmp(result,"abc"));
#else
    assert(committed==1 && !strcmp(result,"a"));
#endif
    puts("Board UI navigation, visible pages, timer editing and password entry passed");
}
