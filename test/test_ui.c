/* Exercise the real shell, tinymenu, color compositor and dirty-row driver on host. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/shell.h"
#include "ui/app.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/hardware.h"
#include "hal/display.h"

static uint16_t panel[LCD_WIDTH * LCD_HEIGHT];
static uint32_t now;
static shell_key_t pending = KEY_NONE;
static bool pending_long;
static int entered, left, committed;
static char result[129];
static const char *output_dir;
esp_err_t st7735_init(void) { return ESP_OK; }
void st7735_write_rows(int y, int rows, const uint16_t *pixels) {
    assert(y >= 0 && y + rows <= LCD_HEIGHT);
    memcpy(panel + y * LCD_WIDTH, pixels, rows * LCD_WIDTH * sizeof(*pixels));
}
uint32_t hardware_millis(void) { return now; }
void clock_update(bool online) { (void)online; }
bool clock_text(char out[6]) { memcpy(out, "12:34", 6); return true; }
void wifi_manager_snapshot(wifi_snapshot_t *out) { memset(out, 0, sizeof(*out)); }
void buttons_poll(uint32_t time, input_handler_t handler, void *user) {
    (void)time;
    if (pending != KEY_NONE) {
        shell_key_t key = pending;
        pending = KEY_NONE;
        handler(key, pending_long, user);
    }
}
static void enter(void) { entered++; }
static void leave(void) { left++; }
static void empty(void) {}
const app_t wifi_app = {.title="Wi-Fi", .enter=enter, .leave=leave, .draw=empty};
#define APP(name, label) const app_t name = {.title=label, .draw=empty}
APP(light_app,"Light"); APP(thermometer_app,"Temp"); APP(sound_app,"Sound");
APP(morse_app,"Morse"); APP(games_app,"Games"); APP(buttons_app,"Buttons");
APP(mqtt_app,"MQTT"); APP(system_app,"System"); APP(about_app,"About");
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
    shell_edit("Password", "", 63, true, done);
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
    assert(display_init()==ESP_OK);
    shell_init(); settle();
    snapshot("home");
    /* Scroll to the end, back to the first item and enter. */
    key(KEY_UP,false); key(KEY_DOWN,false); key(KEY_A,false);
    assert(entered==1);
    shell_edit("Name", "", 3, false, chained); settle();
    key(KEY_A,false); /* insert a */
    key(KEY_DOWN,false); /* a -> delete -> right -> left -> save */
    key(KEY_DOWN,false); key(KEY_DOWN,false); key(KEY_DOWN,false);
    key(KEY_A,false);
    assert(committed==1 && !strcmp(result,"a"));
    /* A completion opened the password editor; short B cancels just that editor. */
    key(KEY_B,false); assert(left==0 && committed==1);
    shell_edit("Password", "alpha", 63, true, done); settle();
    uint16_t masked[sizeof(panel)/sizeof(panel[0])]; memcpy(masked,panel,sizeof(panel));
    snapshot("password");
    shell_edit("Password", "bravo", 63, true, done); settle();
    assert(!memcmp(masked,panel,sizeof(panel))); /* equal lengths conceal all characters */
    shell_edit("Password", "bravo", 63, false, done); settle();
    assert(memcmp(masked,panel,sizeof(panel)));
    /* Dirty text requires two B clicks to discard, with no commit. */
    key(KEY_A,false); key(KEY_B,false); assert(left==0 && committed==1);
    key(KEY_B,false); assert(left==0 && committed==1);
    /* Long B exits an editor and its app in one action. */
    shell_edit("Name", "draft", 10, false, done);
    key(KEY_B,true); assert(left==1 && committed==1);
    key(KEY_A,false); assert(entered==2);
    key(KEY_B,false); assert(left==2);
    /* Dynamic menus shrinking below the prior selection must render safely. */
    static tm_option options[12];
    for (int i=0;i<12;i++) options[i]=(tm_option){.text="Network",.kind=TM_OPTION_INT,.val=i};
    ui_menu(16,112,12,11,options);
    ui_menu(16,112,1,0,options);
    puts("Shell navigation, chained edits, masking and rendering tests passed");
}
