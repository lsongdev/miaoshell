#include <stdio.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display.h"

/* The manage page shows connection details above its list. */
#define HEADER_Y UI_CONTENT_Y
#define MANAGE_LIST_Y 46
#define BUSY "Wi-Fi busy, try again"

typedef enum { PAGE_NETWORKS, PAGE_MANAGE, PAGE_FORGET } page_t;
typedef enum { MANAGE_RECONNECT, MANAGE_PAUSE, MANAGE_HIDDEN, MANAGE_FORGET, MANAGE_COUNT } manage_item_t;

static const char *const manage_labels[MANAGE_COUNT] = {
    "Reconnect", "Pause auto-connect", "Join hidden network", "Forget saved network",
};

static page_t page;
static int selected;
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

static void hidden_ssid_entered(const char *ssid)
{
    if (!ssid[0] || strlen(ssid) > 32) {
        shell_notify("SSID must be 1-32 chars");
        return;
    }
    snprintf(chosen_ssid, sizeof(chosen_ssid), "%s", ssid);
    shell_edit("Password (blank = open)", "", 63, true, connect_chosen);
}

static void join_network(int index)
{
    const wifi_snapshot_t *w = shell_wifi();
    if (w->policy.scanning) { shell_notify("Scan in progress"); return; }
    const wifi_network_t *ap = &w->networks[index];
    if (!ap->personal) { shell_notify("Security type unsupported"); return; }
    if (online(w) && !strcmp(w->active_ssid, ap->ssid)) { shell_notify("Already connected"); return; }
    snprintf(chosen_ssid, sizeof(chosen_ssid), "%s", ap->ssid);
    if (ap->secured) shell_edit("Password", "", 63, true, connect_chosen);
    else connect_chosen("");
}

static void manage_action(int item)
{
    const wifi_snapshot_t *w = shell_wifi();
    switch (item) {
    case MANAGE_RECONNECT:
        if (!w->active_ssid[0] && !w->saved_ssid[0]) shell_notify("No saved network");
        else shell_notify(wifi_manager_resume() ? "Reconnecting..." : BUSY);
        break;
    case MANAGE_PAUSE:
        shell_notify(wifi_manager_pause() ? "Auto-connect paused" : BUSY);
        break;
    case MANAGE_HIDDEN:
        shell_edit("Hidden network SSID", "", 32, false, hidden_ssid_entered);
        break;
    case MANAGE_FORGET:
        page = PAGE_FORGET;
        break;
    }
}

static void enter(void)
{
    page = PAGE_NETWORKS;
    selected = 0;
    if (!wifi_manager_scan()) shell_notify(BUSY);
}

static void tick(uint32_t now)
{
    (void)now;
    /* Scan results may shrink under the cursor. */
    if (page == PAGE_NETWORKS && (size_t)selected > shell_wifi()->count) selected = 0;
}

static bool input(shell_key_t key)
{
    const wifi_snapshot_t *w = shell_wifi();
    if (page == PAGE_FORGET) {
        if (key == KEY_A) {
            shell_notify(wifi_manager_forget() ? "Forgetting network..." : BUSY);
            page = PAGE_MANAGE;
        }
        if (key == KEY_B) page = PAGE_MANAGE;
        return true;
    }
    if (key == KEY_B) {
        if (page != PAGE_MANAGE) return false;
        page = PAGE_NETWORKS;
        selected = 0;
        return true;
    }
    if (page == PAGE_NETWORKS && key == KEY_LEFT) {
        selected = 0;
        shell_notify(wifi_manager_scan() ? "Scanning..." : BUSY);
        return true;
    }

    int count = page == PAGE_MANAGE ? MANAGE_COUNT : (int)w->count + 1;
    if (key == KEY_UP) selected = (selected + count - 1) % count;
    if (key == KEY_DOWN) selected = (selected + 1) % count;
    if (key != KEY_A && key != KEY_RIGHT) return true;

    if (page == PAGE_MANAGE) {
        manage_action(selected);
    } else if ((size_t)selected < w->count) {
        join_network(selected);
    } else {
        page = PAGE_MANAGE;
        selected = 0;
    }
    return true;
}

static uint16_t state_color(const wifi_policy_t *p)
{
    switch (p->state) {
    case NET_ONLINE: return COLOR_SUCCESS;
    case NET_FAILED: return COLOR_DANGER;
    case NET_IDLE: return COLOR_MUTED;
    default: return COLOR_WARNING;
    }
}

static void draw_header(void)
{
    const wifi_snapshot_t *w = shell_wifi();
    ui_status_line(HEADER_Y, state_color(&w->policy),
                   online(w) ? w->active_ssid : wifi_policy_note(&w->policy));

    char detail[48];
    if (online(w)) snprintf(detail, sizeof(detail), "IP %s", w->ip);
    else if (w->saved_ssid[0]) snprintf(detail, sizeof(detail), "Saved: %s", w->saved_ssid);
    else snprintf(detail, sizeof(detail), "No saved network");

    const char *scan = NULL;
    uint16_t scan_color = COLOR_MUTED;
    if (w->policy.scanning) scan = "Scan...";
    else if (w->policy.scan_requested) scan = "Queued";
    else if (w->save_failed && online(w)) { scan = "Save failed"; scan_color = COLOR_DANGER; }
    else if (w->policy.scan_failed) { scan = "Scan failed"; scan_color = COLOR_DANGER; }

    int right = LCD_WIDTH - UI_MARGIN;
    if (scan) {
        right -= display_text_width(scan, 1);
        display_text(right, HEADER_Y + 12, scan_color, 1, scan);
        right -= 6;
    }
    display_text_fit(UI_MARGIN + 9, HEADER_Y + 12, right - UI_MARGIN - 9, COLOR_MUTED, 1, detail);
    ui_divider(MANAGE_LIST_Y - 4);
}

static void draw_network_row(int index, const ui_row_t *row, void *ctx)
{
    const wifi_snapshot_t *w = ctx;
    if ((size_t)index == w->count) {
        ui_row_label(row, row->fg, "Manage networks");
        ui_row_chevron(row);
        return;
    }
    const wifi_network_t *ap = &w->networks[index];
    bool active = !strcmp(w->active_ssid, ap->ssid);
    bool connected = active && online(w);
    uint16_t name_color = !ap->personal ? row->muted : connected && !row->selected ? COLOR_ACCENT : row->fg;
    int x = row->x + 6, y = row->y + 4, right = row->x + row->w - 17;

    if (ap->secured) ui_lock_icon(x, y, row->muted);
    /* The network being used carries its connection state. */
    if (active && w->policy.state != NET_IDLE) {
        const char *mark = connected ? NULL : w->policy.state == NET_FAILED ? "!" : "...";
        uint16_t color = row->selected ? row->fg : connected ? COLOR_ACCENT
                         : w->policy.state == NET_FAILED ? COLOR_DANGER : COLOR_WARNING;
        int width = mark ? display_text_width(mark, 1) : 5;
        right -= width + 7;
        if (mark) display_text(right + 4, y, color, 1, mark);
        else display_glyph(right + 4, y, color, 1, DISPLAY_GLYPH_CHECK);
    }
    display_text_fit(x + 10, y, right - x - 12, name_color, 1, ap->ssid);
    ui_signal_icon(row->x + row->w - 16, row->y + 3, ui_rssi_bars(ap->rssi),
                   row->fg, row->selected ? COLOR_ACCENT : COLOR_DIVIDER);
}

static void draw_manage_row(int index, const ui_row_t *row, void *ctx)
{
    (void)ctx;
    uint16_t color = index == MANAGE_FORGET && !row->selected ? COLOR_DANGER : row->fg;
    ui_row_label(row, color, manage_labels[index]);
}

static void draw_forget(void)
{
    const wifi_snapshot_t *w = shell_wifi();
    ui_text_center(32, COLOR_TEXT, 1, "Forget saved network?");
    if (w->saved_ssid[0]) {
        char name[24];
        snprintf(name, sizeof(name), "%.22s", w->saved_ssid);
        ui_text_center(50, COLOR_ACCENT, 1, name);
    }
    ui_text_center(70, COLOR_MUTED, 1, "Its password is erased");
    ui_text_center(82, COLOR_MUTED, 1, "and auto-connect stops.");
    ui_divider(100);
    display_text(28, 108, COLOR_DANGER, 1, "A Forget");
    display_text(90, 108, COLOR_TEXT, 1, "B Cancel");
}

static void draw(void)
{
    const wifi_snapshot_t *w = shell_wifi();
    if (page == PAGE_FORGET) { draw_forget(); return; }
    if (page == PAGE_MANAGE) {
        draw_header();
        ui_list(MANAGE_LIST_Y, MANAGE_COUNT, MANAGE_COUNT, selected, draw_manage_row, NULL);
        return;
    }
    ui_list(UI_LIST_Y, UI_LIST_ROWS, (int)w->count + 1, selected, draw_network_row, (void *)w);
    if (!w->count)
        ui_text_center(UI_LIST_Y + UI_ROW_H + 12, COLOR_MUTED, 1,
                       w->policy.scanning || w->policy.scan_requested ? "Searching..." : "No networks found");
}

static const char *badge(void)
{
    switch (shell_wifi()->policy.state) {
    case NET_ONLINE: return "On";
    case NET_IDLE: return "Off";
    case NET_FAILED: return "Error";
    default: return "...";
    }
}

const app_t wifi_app = {
    .title = "Wi-Fi",
    .enter = enter,
    .tick = tick,
    .input = input,
    .draw = draw,
    .badge = badge,
};
