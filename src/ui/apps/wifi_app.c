#include <stdio.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display.h"

#define BUSY "Wi-Fi busy, try again"
enum { ITEM_STATUS, ITEM_IP, ITEM_NETWORK, ITEM_FORGET, ITEM_SCAN, ACTION_COUNT };

static int selected;
static bool confirming, scan_pending, scanned;
static uint32_t scan_revision;
/* A manual scan replaces this list once. Live connection snapshots never reorder it. */
static wifi_network_t networks[WIFI_MAX_NETWORKS];
static size_t network_count;
static char chosen_ssid[33];
static bool online(const wifi_snapshot_t *w) { return w->policy.state == NET_ONLINE; }

static void connect_chosen(const char *password)
{
    if (password[0] && strlen(password) < 8) {
        shell_notify("Password needs 8+ chars");
        return;
    }
    if (!wifi_manager_join(chosen_ssid, password)) {
        shell_notify(BUSY);
        return;
    }
    char message[64];
    snprintf(message, sizeof(message), "Connecting to %s", chosen_ssid);
    shell_notify(message);
}

static void join_network(size_t index)
{
    const wifi_snapshot_t *w = shell_wifi();
    const wifi_network_t *ap = &networks[index];
    if (!ap->personal) { shell_notify("Security type unsupported"); return; }
    if (online(w) && !strcmp(w->active_ssid, ap->ssid)) { shell_notify("Already connected"); return; }
    snprintf(chosen_ssid, sizeof(chosen_ssid), "%s", ap->ssid);
    if (ap->secured) shell_edit("Password", "", 63, true, connect_chosen);
    else connect_chosen("");
}

static void scan(void)
{
    const wifi_snapshot_t *w = shell_wifi();
    if (scan_pending || w->policy.scanning || w->policy.scan_requested) {
        shell_notify("Scan in progress");
        return;
    }
    if (!wifi_manager_scan()) { shell_notify(BUSY); return; }
    scan_revision = w->scan_revision;
    scan_pending = true;
}

static void enter(void)
{
    selected = ITEM_FORGET;
    confirming = false;
}

static void tick(uint32_t now)
{
    (void)now;
    const wifi_snapshot_t *w = shell_wifi();
    if (!scan_pending || w->scan_revision == scan_revision) return;
    scan_pending = false;
    if (w->policy.scan_failed) { shell_notify("Scan failed, try again"); return; }
    network_count = w->count > WIFI_MAX_NETWORKS ? WIFI_MAX_NETWORKS : w->count;
    memcpy(networks, w->networks, network_count * sizeof(*networks));
    scanned = true;
    /* Results open directly below Scan, without a page change. */
    selected = ITEM_SCAN;
}

static bool input(shell_key_t key)
{
    const wifi_snapshot_t *w = shell_wifi();
    if (confirming) {
        if (key == KEY_A) {
            shell_notify(wifi_manager_forget() ? "Forgetting network..." : BUSY);
            confirming = false;
        }
        if (key == KEY_B) confirming = false;
        return true;
    }
    if (key == KEY_B) return false;
    int count = ACTION_COUNT + (int)network_count;
    if (key == KEY_UP) selected = ui_menu_move(selected, count, -1);
    if (key == KEY_DOWN) selected = ui_menu_move(selected, count, 1);
    if (key != KEY_A && key != KEY_RIGHT) return true;
    if (selected < ITEM_FORGET) return true;
    if (selected == ITEM_FORGET) {
        if (!w->saved_ssid[0] && !w->active_ssid[0]) shell_notify("No saved network");
        else confirming = true;
    } else if (selected == ITEM_SCAN) {
        scan();
    } else if (scan_pending) {
        shell_notify("Scan in progress");
    } else {
        join_network((size_t)(selected - ACTION_COUNT));
    }
    return true;
}

static void draw_forget(void)
{
    const wifi_snapshot_t *w = shell_wifi();
    ui_text_center(32, COLOR_TEXT, 1, "Forget saved network?");
    char name[24];
    snprintf(name, sizeof(name), "%.22s", w->saved_ssid[0] ? w->saved_ssid : w->active_ssid);
    ui_text_center(50, COLOR_ACCENT, 1, name);
    ui_text_center(70, COLOR_MUTED, 1, "Its password is erased");
    ui_text_center(82, COLOR_MUTED, 1, "and auto-connect stops.");
    ui_divider(100);
    display_text(28, 108, COLOR_DANGER, 1, "A Forget");
    display_text(90, 108, COLOR_TEXT, 1, "B Cancel");
}

static void draw(void)
{
    if (confirming) { draw_forget(); return; }
    const wifi_snapshot_t *w = shell_wifi();
    static tm_option options[WIFI_MAX_NETWORKS + ACTION_COUNT];
    static char values[WIFI_MAX_NETWORKS][24];
    bool active = online(w) || w->policy.state == NET_CONNECTING || w->policy.state == NET_DHCP;
    const char *ssid = active ? w->active_ssid : w->saved_ssid;
    options[ITEM_STATUS] = (tm_option){.text="Status", .kind=TM_OPTION_TEXT,
                                     .content=wifi_policy_note(&w->policy), .mark=' '};
    options[ITEM_IP] = (tm_option){.text="IP", .kind=TM_OPTION_TEXT,
                                 .content=online(w) && w->ip[0] ? w->ip : "--", .mark=' '};
    options[ITEM_NETWORK] = (tm_option){.text=active ? "Wi-Fi" : "Saved", .kind=TM_OPTION_TEXT,
                                      .content=ssid[0] ? ssid : "(none)", .mark=' '};
    options[ITEM_FORGET] = (tm_option){.text="Forget", .mark='!'};
    const char *status = scan_pending ? (w->policy.scan_requested ? "Queued" : "Scanning...")
        : !scanned ? "" : network_count ? "" : "No networks";
    options[ITEM_SCAN] = (tm_option){.text="Scan", .kind=TM_OPTION_TEXT, .content=status};
    for (size_t i = 0; i < network_count; i++) {
        const wifi_network_t *ap = &networks[i];
        const char *state = !ap->personal ? "N/A" : online(w) && !strcmp(w->active_ssid, ap->ssid) ? "On" : "";
        snprintf(values[i], sizeof(values[i]), "%s %ddBm", state, ap->rssi);
        options[i + ACTION_COUNT] = (tm_option){.text=ap->ssid, .kind=TM_OPTION_TEXT,
                                               .content=values[i], .mark=ap->secured ? '*' : ' '};
    }
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, ACTION_COUNT + network_count, selected, options);
}

const app_t wifi_app = {.title="Wi-Fi", .enter=enter, .tick=tick, .input=input, .draw=draw};
