#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/registry.h"
#include "apps/kimi/client.h"
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/widgets.h"
#include "ui/theme.h"

static wifi_snapshot_t wifi;
static kimi_snapshot_t status;
static kimi_settings_t settings;
static shell_edit_done_t edit_done;
static unsigned requests, saves, invalidations;
static bool fail_save;
static int selected, count;
static char labels[6][32], values[6][64], note[64];
static uint32_t now;
uint32_t hardware_millis(void) { return now; }
const wifi_snapshot_t *shell_wifi(void) { return &wifi; }
esp_err_t kimi_settings_load(kimi_settings_t *s) { *s=settings; return ESP_OK; }
bool kimi_settings_valid(const kimi_settings_t *s) { return !strchr(s->token,'\n'); }
esp_err_t kimi_settings_save(const kimi_settings_t *s) { saves++; if (fail_save) return 1; settings=*s; return ESP_OK; }
void kimi_client_snapshot(kimi_snapshot_t *out) { *out=status; }
void kimi_client_invalidate(void) { invalidations++; memset(&status,0,sizeof(status)); }
bool kimi_client_refresh(const kimi_settings_t *s) { assert(s->token[0]); requests++; status.busy=true; return true; }
void shell_notify(const char *s) { snprintf(note,sizeof(note),"%s",s); }
void shell_edit(const char *title,const char *value,size_t limit,shell_edit_done_t done) {
    assert(!strcmp(title,"Kimi token") && strlen(value)<=limit && limit==KIMI_TOKEN_MAX); edit_done=done;
}
int ui_menu_move(int s,int total,int delta) { return (s+delta+total)%total; }
void ui_progress(int x,int y,int w,int h,int percent,uint16_t color) {
    assert(x>=0 && y>=0 && x+w<=LCD_WIDTH && y+h<=LCD_HEIGHT && percent>=0 && percent<=100); (void)color;
}
void ui_menu(int y,int height,int total,int s,tm_option *rows) {
    assert(y>=0 && height+y==LCD_HEIGHT && total<=6 && s>=0 && s<total);
    count=total; selected=s;
    for (int i=0;i<total;i++) {
        snprintf(labels[i],sizeof(labels[i]),"%s",rows[i].text);
        snprintf(values[i],sizeof(values[i]),"%s",rows[i].content ? rows[i].content : "");
    }
}
static void key(shell_key_t k) { kimi_app.input(k); kimi_app.draw(); }
static void select_row(int row) { while (selected!=row) key(KEY_DOWN); }
static void tick(uint32_t time) { now=time; kimi_app.tick(now); kimi_app.draw(); }
int main(void) {
    kimi_app.init(); kimi_app.enter(); kimi_app.draw();
    assert(count==6 && selected==5 && !strcmp(values[5],"(none)"));
    tick(0); assert(requests==0);
    key(KEY_A); assert(edit_done); edit_done("token"); kimi_app.draw();
    assert(saves==1 && invalidations==1 && !strcmp(values[5],"********"));
    select_row(3); key(KEY_A); assert(requests==0 && !strcmp(note,"Connect Wi-Fi first"));
    wifi.policy.state=NET_ONLINE; tick(0); assert(requests==1);
    tick(50000); key(KEY_A); assert(requests==1); /* No queued duplicate requests. */
    status.busy=false; status.has_data=true; strcpy(status.note,"Updated");
    status.usage.scope=(kimi_quota_t){.valid=true,.limit=100,.used=37,.remaining=63};
    tick(100); assert(strstr(values[0],"37%") && requests==1);
    tick(29999); assert(requests==1); tick(30000); assert(requests==2);
    status.busy=false; tick(30001);
    select_row(4); key(KEY_A); tick(90000); assert(requests==2); /* Auto off. */
    select_row(3); key(KEY_A); assert(requests==3); status.busy=false;
    select_row(0); key(KEY_A); assert(count==4 && !strcmp(values[0],"37") && !strcmp(values[1],"63"));
    assert(kimi_app.input(KEY_B)); kimi_app.draw(); assert(count==6 && selected==0);
    assert(!kimi_app.input(KEY_B));
    select_row(5); key(KEY_A); fail_save=true; edit_done("new-token");
    assert(invalidations==1 && !strcmp(settings.token,"token"));
    fail_save=false; edit_done("bad\ntoken"); assert(invalidations==1);
    edit_done(""); kimi_app.draw(); assert(invalidations==2 && !strcmp(values[0],"--") && !settings.token[0]);
    tick(120000); assert(requests==3);
    /* Unsigned millis wrap keeps the 30-second refresh schedule. */
    edit_done("token"); tick(UINT32_MAX-10000); assert(requests==4); status.busy=false;
    select_row(4); key(KEY_A); tick(10000); assert(requests==4); tick(20000); assert(requests==5);
    puts("Kimi native menus, refresh admission, editing, save errors and rollover tests passed");
}
