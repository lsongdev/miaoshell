#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/registry.h"
#include "apps/codex/client.h"
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/widgets.h"
#include "ui/theme.h"

static wifi_snapshot_t wifi;
static codex_snapshot_t status;
static codex_settings_t settings;
static shell_edit_done_t edit_done;
static unsigned requests, invalidations;
static bool fail_save;
static int selected,count;
static char labels[10][32],values[10][64],note[64];
static uint32_t now;
uint32_t hardware_millis(void) { return now; }
const wifi_snapshot_t *shell_wifi(void) { return &wifi; }
esp_err_t codex_settings_load(codex_settings_t *s) { *s=settings; return ESP_OK; }
bool codex_settings_valid(const codex_settings_t *s) { return !strchr(s->token,'\n') && !strchr(s->account,'\n'); }
esp_err_t codex_settings_save(const codex_settings_t *s) { if (fail_save) return 1; settings=*s; return ESP_OK; }
void codex_client_snapshot(codex_snapshot_t *out) { *out=status; }
void codex_client_invalidate(void) { invalidations++; memset(&status,0,sizeof(status)); }
bool codex_client_refresh(const codex_settings_t *s) { assert(s->token[0] && s->account[0]); requests++; status.busy=true; return true; }
void shell_notify(const char *s) { snprintf(note,sizeof(note),"%s",s); }
void shell_edit(const char *title,const char *value,size_t limit,shell_edit_done_t done) {
    assert(strlen(value)<=limit);
    assert((!strcmp(title,"Codex token") && limit==CODEX_TOKEN_MAX) || (!strcmp(title,"Account ID") && limit==CODEX_ACCOUNT_MAX)); edit_done=done;
}
int ui_menu_move(int s,int total,int delta) { return (s+delta+total)%total; }
void ui_progress(int x,int y,int w,int h,int percent,uint16_t color) {
    assert(x>=0 && y>=0 && x+w<=LCD_WIDTH && y+h<=LCD_HEIGHT && percent>=0 && percent<=100); (void)color;
}
void ui_menu(int y,int height,int total,int s,tm_option *rows) {
    assert(y>=0 && height+y==LCD_HEIGHT && total<=10 && s>=0 && s<total); count=total; selected=s;
    for (int i=0;i<total;i++) {
        snprintf(labels[i],sizeof(labels[i]),"%s",rows[i].text);
        snprintf(values[i],sizeof(values[i]),"%s",rows[i].content ? rows[i].content : "");
    }
}
static void key(shell_key_t k) { codex_app.input(k); codex_app.draw(); }
static void select_row(const char *label) { for (int i=0;i<12;i++) { if (!strcmp(labels[selected],label)) return; key(KEY_DOWN); } assert(!"missing row"); }
static void tick(uint32_t time) { now=time; codex_app.tick(now); codex_app.draw(); }
int main(void) {
    codex_app.init(); codex_app.enter(); codex_app.draw();
    assert(count==8 && selected==6); key(KEY_A); edit_done("token"); tick(0); assert(requests==0);
    select_row("Account ID"); key(KEY_A); edit_done("account"); tick(0); assert(requests==0);
    select_row("Refresh"); key(KEY_A); assert(!strcmp(note,"Connect Wi-Fi first"));
    wifi.policy.state=NET_ONLINE; tick(0); assert(requests==1);
    key(KEY_A); tick(50000); assert(requests==1);
    status.busy=false; status.has_data=true; strcpy(status.note,"Updated");
    status.usage.primary=(codex_window_t){.valid=true,.used_percent=37.5,.period_seconds=18000};
    strcpy(status.usage.plan,"plus"); status.usage.unlimited_credits=true;
    tick(100); assert(!strcmp(labels[0],"Limit 5h") && strstr(values[0],"38%") && !strcmp(values[3],"Unlimited"));
    status.usage.review_primary=(codex_window_t){.valid=true,.used_percent=5,.period_seconds=604800};
    tick(101); assert(count==9); select_row("Review 7d");
    status.usage.review_primary.valid=false; tick(102);
    assert(count==8 && !strcmp(labels[selected],"Refresh"));
    tick(30000); assert(requests==2); status.busy=false;
    select_row("Auto refresh"); key(KEY_A); tick(90000); assert(requests==2);
    select_row("Limit 5h"); key(KEY_A); assert(count==4 && !strcmp(values[0],"37.5%") && !strcmp(values[1],"62.5%"));
    assert(codex_app.input(KEY_B)); codex_app.draw(); assert(count==8 && selected==0);
    assert(!codex_app.input(KEY_B));
    select_row("Account ID"); key(KEY_A); fail_save=true; edit_done("other"); assert(invalidations==2 && !strcmp(settings.account,"account"));
    fail_save=false; edit_done("bad\naccount"); assert(invalidations==2);
    edit_done("other"); assert(invalidations==3 && !strcmp(settings.account,"other"));
    select_row("Token"); key(KEY_A); edit_done(""); tick(120000); assert(requests==2 && !settings.token[0]);
    puts("Codex native menus, account credentials, throttling and old-account invalidation passed");
}
