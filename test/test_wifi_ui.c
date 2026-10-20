/* Manual scanning must never be triggered by entry, drawing, navigation or joining. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/registry.h"
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/widgets.h"
#include "boards/board.h"
#include "hal/display/display.h"

static wifi_snapshot_t wifi;
static int scans, joins, forgets, count, selected;
static bool queue_ok = true;
static char labels[29][40], values[29][64], joined[33], password[64];
static shell_edit_done_t edit_done;
const wifi_snapshot_t *shell_wifi(void) { return &wifi; }
bool wifi_manager_scan(void) { if (!queue_ok) return false; scans++; return true; }
bool wifi_manager_join(const char *ssid, const char *value) {
    if (!queue_ok) return false;
    joins++; snprintf(joined,sizeof(joined),"%s",ssid); snprintf(password,sizeof(password),"%s",value); return true;
}
bool wifi_manager_forget(void) { forgets++; return queue_ok; }
void shell_notify(const char *message) { (void)message; assert(!"Wi-Fi feedback must use menu rows"); }
void shell_edit(const char *title, const char *initial, size_t limit, shell_edit_done_t done) {
    (void)title; assert(!initial[0] && limit==63); edit_done=done;
}
int ui_menu_move(int index, int total, int delta) { return (index+total+delta)%total; }
void ui_menu(int y, int height, int total, int selection, tm_option *options) {
    assert(y==0 && height==LCD_HEIGHT && total<=29);
    count=total; selected=selection;
    for (int i=0;i<total;i++) {
        snprintf(labels[i],sizeof(labels[i]),"%s",options[i].text);
        snprintf(values[i],sizeof(values[i]),"%s",options[i].content ? options[i].content : "");
    }
}
static void key(shell_key_t key) { wifi_app.input(key); wifi_app.tick(0); wifi_app.draw(); }
static int find(const char *label) {
    for (int i=0;i<count;i++) if (!strcmp(labels[i],label)) return i;
    return -1;
}
static void select_row(const char *label) {
    for (int i=0;i<30;i++) {
        if (selected==find(label)) return;
        key(KEY_DOWN);
    }
    assert(!"missing selectable row");
}
int main(void) {
    wifi_app.enter(); wifi_app.draw();
    assert(count==2 && find("Not connected")>=0 && find("Scan")>=0);
    assert(find("Forget")==-1 && find("--")==-1 && scans==0);
    wifi.policy.state=NET_ONLINE;
    strcpy(wifi.active_ssid,"Current"); strcpy(wifi.saved_ssid,"Current"); strcpy(wifi.ip,"192.168.1.42");
    wifi.count=1; strcpy(wifi.networks[0].ssid,"Stale service result");
    wifi_app.enter(); wifi_app.tick(0); wifi_app.draw();
    assert(scans==0 && count==4 && find("Current")>=0 && find("192.168.1.42")>=0);
    assert(find("Status")==-1 && find("IP")==-1 && find("Wi-Fi")==-1);
    select_row("Current"); key(KEY_A); assert(scans==0 && joins==0 && forgets==0);
    select_row("Forget"); key(KEY_LEFT); assert(scans==0);
    key(KEY_A); assert(find("Cancel")>=0); key(KEY_B); assert(forgets==0);
    key(KEY_A); key(KEY_A); assert(forgets==1);
    assert(!strcmp(values[find("Forget")],"Forgetting network..."));
    select_row("Scan"); key(KEY_A); assert(scans==1 && find("Scanning...")>=0);
    key(KEY_A); assert(scans==1);
    wifi_app.tick(0); wifi_app.draw(); assert(count==4);
    wifi.count=3;
    wifi.networks[0]=(wifi_network_t){.ssid="Current",.rssi=-25,.personal=true};
    wifi.networks[1]=(wifi_network_t){.ssid="Open",.rssi=-42,.personal=true};
    wifi.networks[2]=(wifi_network_t){.ssid="Secure",.rssi=-71,.personal=true,.secured=true};
    wifi.scan_revision++; wifi_app.tick(0); wifi_app.draw();
    assert(count==6 && !strcmp(labels[selected],"Scan again"));
    assert(strstr(values[find("Open")],"-42dBm")); /* connected network appears only in the overview */
    strcpy(wifi.networks[1].ssid,"Other"); wifi.networks[1].rssi=-90; wifi.count=1; wifi.scan_revision++;
    wifi_app.tick(0); wifi_app.draw();
    assert(count==6 && find("Open")>=0 && strstr(values[find("Open")],"-42dBm"));
    select_row("Open"); key(KEY_A); assert(joins==1 && !strcmp(joined,"Open") && !password[0] && scans==1);
    select_row("Secure"); key(KEY_A); assert(edit_done);
    edit_done("short"); wifi_app.draw();
    assert(joins==1 && !strcmp(values[find("Secure")],"Password needs 8+ chars"));
    queue_ok=false; edit_done("password123"); wifi_app.draw();
    assert(joins==1 && strstr(values[selected],"busy"));
    queue_ok=true;
    edit_done("password123"); wifi_app.draw();
    assert(joins==2 && !strcmp(joined,"Secure") && !strcmp(password,"password123"));
    assert(!strcmp(values[find("Secure")],"Connecting..."));
    /* Changes to conditional rows preserve the selected network identity. */
    wifi.ip[0]=0; wifi_app.draw(); assert(count==5 && !strcmp(labels[selected],"Secure"));
    wifi.policy.state=NET_FAILED; wifi.policy.error=NET_ERROR_AUTH;
    wifi_app.draw(); assert(find("192.168.1.42")==-1 && find("Check password; retry")>=0);
    assert(!strcmp(labels[selected],"Secure"));
    strcpy(wifi.active_ssid,"Secure"); wifi_app.tick(0); wifi_app.draw();
    assert(!strcmp(values[selected],"Check password; retry"));
    assert(!strcmp(labels[selected],"Secure"));
    wifi_app.enter(); wifi_app.draw(); assert(scans==1 && count==7);
    select_row("Scan again"); key(KEY_A); assert(scans==2);
    wifi.policy.scan_failed=true; wifi.scan_revision++; wifi_app.tick(0); wifi_app.draw();
    assert(count==7 && strstr(values[find("Scan again")],"failed"));
    key(KEY_A); assert(scans==3);
    wifi.policy.scan_failed=false; wifi.count=0; wifi.scan_revision++; wifi_app.tick(0); wifi_app.draw();
    assert(find("Open")==-1 && !strcmp(values[find("Scan again")],"No networks"));
    queue_ok=false; key(KEY_A); assert(scans==3 && strstr(values[find("Scan again")],"busy"));
    queue_ok=true; key(KEY_A); assert(scans==4);
    wifi.scan_revision++; wifi_app.tick(0);
    /* Forget disappearing must not retarget the selection to a network or invalid row. */
    select_row("Forget");
    wifi.policy.state=NET_IDLE; wifi.saved_ssid[0]=0; wifi.active_ssid[0]=0;
    wifi_app.draw(); assert(count==2 && find("Forget")==-1 && !strcmp(labels[selected],"Scan again"));
    assert(!wifi_app.input(KEY_B));
    puts("Compact Wi-Fi menus, manual scans, stable selection, connection and forget tests passed");
}
