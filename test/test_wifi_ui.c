/* Manual scanning must never be triggered by entry, drawing, navigation or joining. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/app.h"
#include "ui/widgets.h"
#include "hal/display.h"

static wifi_snapshot_t wifi;
static int scans, joins, forgets, count, selected;
static bool queue_ok = true, secret;
static char labels[29][40], values[29][40], note[64], joined[33], password[64];
static char shown_ip[32], shown_ssid[40];
static shell_edit_done_t edit_done;
const wifi_snapshot_t *shell_wifi(void) { return &wifi; }
bool wifi_manager_scan(void) { if (!queue_ok) return false; scans++; return true; }
bool wifi_manager_join(const char *ssid, const char *value) {
    joins++; snprintf(joined,sizeof(joined),"%s",ssid); snprintf(password,sizeof(password),"%s",value); return true;
}
bool wifi_manager_forget(void) { forgets++; return queue_ok; }
void shell_notify(const char *message) { snprintf(note,sizeof(note),"%s",message); }
void shell_edit(const char *title, const char *initial, size_t limit, bool masked, shell_edit_done_t done) {
    (void)title; assert(!initial[0] && limit==63); secret=masked; edit_done=done;
}
int ui_menu_move(int index, int total, int delta) { return (index+total+delta)%total; }
void ui_menu(int y, int height, int total, int selection, tm_option *options) {
    assert(y==16 && height==112 && total<=29);
    count=total; selected=selection;
    for (int i=0;i<total;i++) {
        snprintf(labels[i],sizeof(labels[i]),"%s",options[i].text);
        snprintf(values[i],sizeof(values[i]),"%s",options[i].content ? options[i].content : "");
        if (i==1) snprintf(shown_ip,sizeof(shown_ip),"%s",values[i]);
        if (i==2) snprintf(shown_ssid,sizeof(shown_ssid),"%s",values[i]);
    }
}
void ui_status_line(int y,uint16_t color,const char *text) { (void)y; (void)color; assert(text && text[0]); }
void ui_info_row(int y,const char *label,const char *value) {
    if (y==31) { assert(!strcmp(label,"IP")); snprintf(shown_ip,sizeof(shown_ip),"%s",value); }
    if (y==43) snprintf(shown_ssid,sizeof(shown_ssid),"%s",value);
}
void ui_divider(int y) { (void)y; }
void ui_text_center(int y,uint16_t color,int scale,const char *text) { (void)y; (void)color; (void)scale; (void)text; }
int display_text(int x,int y,uint16_t color,int scale,const char *text) {
    (void)y; (void)color; (void)scale; (void)text; return x;
}
static void key(shell_key_t key) { wifi_app.input(key); wifi_app.tick(0); wifi_app.draw(); }
int main(void) {
    wifi.policy.state=NET_ONLINE;
    strcpy(wifi.active_ssid,"Current"); strcpy(wifi.saved_ssid,"Current"); strcpy(wifi.ip,"192.168.1.42");
    wifi.count=1; strcpy(wifi.networks[0].ssid,"Stale service result");
    wifi_app.enter(); wifi_app.tick(0); wifi_app.draw();
    assert(scans==0 && count==5 && !strcmp(labels[3],"Forget") && !strcmp(labels[4],"Scan"));
    assert(!strcmp(shown_ip,"192.168.1.42") && !strcmp(shown_ssid,"Current"));
    key(KEY_UP); key(KEY_UP); key(KEY_UP); key(KEY_A);
    assert(scans==0 && joins==0 && forgets==0); /* information rows have no action */
    key(KEY_DOWN); key(KEY_DOWN); key(KEY_DOWN);
    key(KEY_LEFT); assert(scans==0); /* no hidden rescan shortcut */
    key(KEY_A); key(KEY_B); assert(forgets==0); /* forget needs confirmation */
    key(KEY_A); key(KEY_A); assert(forgets==1);
    key(KEY_DOWN); key(KEY_A); assert(scans==1 && count==5);
    key(KEY_A); assert(scans==1 && strstr(note,"progress"));
    /* Publishing an old cached list without a completion cannot update the UI. */
    wifi_app.tick(0); wifi_app.draw(); assert(count==5);
    wifi.count=2;
    wifi.networks[0]=(wifi_network_t){.ssid="Open",.rssi=-42,.personal=true};
    wifi.networks[1]=(wifi_network_t){.ssid="Secure",.rssi=-71,.personal=true,.secured=true};
    wifi.scan_revision++; wifi_app.tick(0); wifi_app.draw();
    assert(count==7 && selected==4 && !strcmp(labels[5],"Open") && strstr(values[5],"-42dBm"));
    /* Live service changes (including another completion) do not reorder the cached results. */
    strcpy(wifi.networks[0].ssid,"Other"); wifi.networks[0].rssi=-90; wifi.count=1; wifi.scan_revision++;
    wifi_app.tick(0); wifi_app.draw();
    assert(count==7 && !strcmp(labels[5],"Open") && strstr(values[5],"-42dBm"));
    key(KEY_DOWN); key(KEY_A); assert(joins==1 && !strcmp(joined,"Open") && !password[0] && scans==1);
    key(KEY_DOWN); key(KEY_A); assert(edit_done && secret);
    edit_done("short"); assert(joins==1);
    edit_done("password123"); assert(joins==2 && !strcmp(joined,"Secure") && !strcmp(password,"password123"));
    wifi_app.enter(); wifi_app.draw(); assert(scans==1 && count==7); /* reentry keeps results */
    key(KEY_DOWN); key(KEY_A); assert(scans==2);
    wifi.policy.scan_failed=true; wifi.scan_revision++; wifi_app.tick(0); wifi_app.draw();
    assert(count==7 && strstr(note,"failed")); /* failure preserves useful prior results */
    key(KEY_A); assert(scans==3);
    wifi.policy.scan_failed=false; wifi.count=0; wifi.scan_revision++; wifi_app.tick(0); wifi_app.draw();
    assert(count==5 && !strcmp(values[4],"No networks"));
    queue_ok=false; key(KEY_A); assert(scans==3 && strstr(note,"busy"));
    queue_ok=true; key(KEY_A); assert(scans==4); /* rejected requests do not lock Scan */
    wifi.scan_revision++; wifi_app.tick(0);
    wifi.policy.state=NET_IDLE; wifi.ip[0]=0; wifi_app.draw(); assert(!strcmp(shown_ip,"--"));
    assert(!wifi_app.input(KEY_B));
    puts("Manual Wi-Fi scan, stable results, connection and forget tests passed");
}
