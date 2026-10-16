#include <stdio.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#define BUSY "Wi-Fi busy, try again"
enum { ITEM_NETWORK, ITEM_DETAIL, ITEM_FORGET, ITEM_SCAN, FIRST_NETWORK };
#define MAX_ROWS (WIFI_MAX_NETWORKS + FIRST_NETWORK)
static tm_option options[MAX_ROWS];
static int row_ids[MAX_ROWS], row_count;
static int confirm_selected;

static int selected = ITEM_SCAN; /* Stable row identity, independent of hidden rows. */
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
        return;
    }
    if (!wifi_manager_scan()) { shell_notify(BUSY); return; }
    scan_revision = w->scan_revision;
    scan_pending = true;
}

static void enter(void)
{
    selected = shell_wifi()->saved_ssid[0] ? ITEM_FORGET : ITEM_SCAN;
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

static void add_row(int id, const char *text, const char *content, char mark)
{
    row_ids[row_count] = id;
    options[row_count++] = (tm_option){.text=text, .kind=content ? TM_OPTION_TEXT : TM_OPTION_PLAIN,
                                      .content=content, .mark=mark};
}

static int build_menu(void)
{
    const wifi_snapshot_t *w = shell_wifi();
    row_count = 0;
    const char *ssid = w->policy.state != NET_IDLE && w->active_ssid[0] ? w->active_ssid : w->saved_ssid;
    if (ssid[0]) {
        add_row(ITEM_NETWORK, ssid, NULL, online(w) ? '+' : w->policy.state == NET_FAILED ? '!' : '-');
        if (online(w)) {
            if (w->ip[0]) add_row(ITEM_DETAIL, w->ip, NULL, ' ');
        } else {
            add_row(ITEM_DETAIL, w->policy.state == NET_IDLE ? "Disconnected" : wifi_policy_note(&w->policy), NULL, ' ');
        }
    } else {
        add_row(ITEM_NETWORK, "Not connected", NULL, ' ');
    }
    if (w->saved_ssid[0]) add_row(ITEM_FORGET, "Forget", NULL, '!');
    const char *scan_label = scan_pending ? (w->policy.scan_requested ? "Scan queued..." : "Scanning...")
        : scanned ? "Scan again" : "Scan";
    add_row(ITEM_SCAN, scan_label, NULL, '>');
    static char values[WIFI_MAX_NETWORKS][20];
    int visible = 0;
    for (size_t i = 0; i < network_count; i++) {
        const wifi_network_t *ap = &networks[i];
        if (online(w) && !strcmp(w->active_ssid, ap->ssid)) continue;
        snprintf(values[i], sizeof(values[i]), ap->personal ? "%ddBm" : "N/A %ddBm", ap->rssi);
        add_row(FIRST_NETWORK + i, ap->ssid, values[i], ap->secured ? '*' : ' ');
        visible++;
    }
    if (scanned && !scan_pending && !visible) {
        for (int i = 0; i < row_count; i++) if (row_ids[i] == ITEM_SCAN) {
            options[i].kind = TM_OPTION_TEXT;
            options[i].content = network_count ? "No other networks" : "No networks";
        }
    }
    /* Keep the selected action/network when status rows appear or disappear. */
    for (int i = 0; i < row_count; i++) if (row_ids[i] == selected) return i;
    selected = ITEM_SCAN;
    for (int i = 0; i < row_count; i++) if (row_ids[i] == selected) return i;
    return 0;
}

static bool input(shell_key_t key)
{
    if (confirming) {
        if (key == KEY_B) confirming = false;
        if (key == KEY_UP) confirm_selected = ui_menu_move(confirm_selected, 4, -1);
        if (key == KEY_DOWN) confirm_selected = ui_menu_move(confirm_selected, 4, 1);
        if (key == KEY_A || key == KEY_RIGHT) {
            if (confirm_selected == 2) {
                shell_notify(wifi_manager_forget() ? "Forgetting network..." : BUSY);
                confirming = false;
            } else if (confirm_selected == 3) confirming = false;
        }
        return true;
    }
    if (key == KEY_B) return false;
    int index = build_menu();
    if (key == KEY_UP) index = ui_menu_move(index, row_count, -1);
    if (key == KEY_DOWN) index = ui_menu_move(index, row_count, 1);
    selected = row_ids[index];
    if (key != KEY_A && key != KEY_RIGHT) return true;
    if (selected == ITEM_FORGET) { confirming = true; confirm_selected = 2; }
    else if (selected == ITEM_SCAN) scan();
    else if (selected >= FIRST_NETWORK) {
        if (scan_pending) shell_notify("Scan in progress");
        else join_network((size_t)(selected - FIRST_NETWORK));
    }
    return true;
}

static void draw(void)
{
    if (confirming) {
        static tm_option confirm[] = {
            {.text="Forget saved network?", .mark=' '},
            {.text="", .mark=' '},
            {.text="Forget", .mark='!'},
            {.text="Cancel", .mark='>'},
        };
        confirm[1].text = shell_wifi()->saved_ssid;
        ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, 4, confirm_selected, confirm);
        return;
    }
    int index = build_menu();
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, row_count, index, options);
}

const app_t wifi_app = {.title="Wi-Fi", .enter=enter, .tick=tick, .input=input, .draw=draw};
