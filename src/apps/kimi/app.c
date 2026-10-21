#include "apps/shared/usage_view.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "client.h"
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display/display.h"
#include "hal/hardware.h"

enum { CODING, WINDOW, TOTAL, REFRESH, AUTO_REFRESH, TOKEN, ITEM_COUNT };
static kimi_settings_t form;
static kimi_snapshot_t snapshot;
static int selected, detail = -1, detail_selected;
static bool auto_refresh = true, attempted;
static uint32_t last_attempt;

static const kimi_quota_t *quota(int row)
{
    return row == CODING ? &snapshot.usage.scope : row == WINDOW ? &snapshot.usage.window : &snapshot.usage.total;
}
static void refresh(uint32_t now, bool manual)
{
    kimi_client_snapshot(&snapshot);
    if (snapshot.busy) return;
    if (!form.token[0]) { if (manual) shell_notify("Configure Kimi token"); return; }
    if (shell_wifi()->policy.state != NET_ONLINE) { if (manual) shell_notify("Connect Wi-Fi first"); return; }
    attempted = true; last_attempt = now;
    if (!kimi_client_refresh(&form) && manual) shell_notify("Kimi busy, try again");
    kimi_client_snapshot(&snapshot);
}
static void set_token(const char *value)
{
    kimi_settings_t next = {0};
    if (strlen(value) > KIMI_TOKEN_MAX) { shell_notify("Token too long"); return; }
    snprintf(next.token, sizeof(next.token), "%s", value);
    if (!kimi_settings_valid(&next)) { shell_notify("Invalid token"); return; }
    if (kimi_settings_save(&next) != ESP_OK) { shell_notify("Could not save token"); return; }
    form = next;
    kimi_client_invalidate();
    kimi_client_snapshot(&snapshot);
    attempted = false;
}
static void init(void) { kimi_settings_load(&form); }
static void enter(void)
{
    selected = form.token[0] ? CODING : TOKEN;
    detail = -1; attempted = false;
    kimi_client_snapshot(&snapshot);
}
static void tick(uint32_t now)
{
    kimi_client_snapshot(&snapshot);
    if (!attempted || (auto_refresh && now - last_attempt >= KIMI_REFRESH_MS)) refresh(now, false);
}
static bool input(shell_key_t key)
{
    if (detail >= 0) {
        if (key == KEY_B || key == KEY_LEFT) { detail = -1; return true; }
        if (key == KEY_UP) detail_selected = ui_menu_move(detail_selected, 4, -1);
        if (key == KEY_DOWN) detail_selected = ui_menu_move(detail_selected, 4, 1);
        if (key == KEY_A || key == KEY_RIGHT) refresh(hardware_millis(), true);
        return true;
    }
    if (key == KEY_B) return false;
    if (key == KEY_UP) selected = ui_menu_move(selected, ITEM_COUNT, -1);
    if (key == KEY_DOWN) selected = ui_menu_move(selected, ITEM_COUNT, 1);
    if (key == KEY_A || key == KEY_RIGHT) {
        if (selected <= TOTAL) { detail = selected; detail_selected = 0; }
        else if (selected == REFRESH) refresh(hardware_millis(), true);
        else if (selected == AUTO_REFRESH) auto_refresh = !auto_refresh;
        else shell_edit("Kimi token", form.token, KIMI_TOKEN_MAX, set_token);
    }
    return true;
}
static void draw_detail(void)
{
    const kimi_quota_t *q = quota(detail);
    static char values[4][32];
    static tm_option rows[4];
    const char *labels[] = {"Used", "Remaining", "Limit", "Reset in"};
    if (q->valid) {
        snprintf(values[0], sizeof(values[0]), "%.15g", q->used);
        snprintf(values[1], sizeof(values[1]), "%.15g", q->remaining);
        snprintf(values[2], sizeof(values[2]), "%.15g", q->limit);
        usage_reset_text(q->reset_at, time(NULL), values[3], sizeof(values[3]));
    } else for (int i = 0; i < 4; i++) strcpy(values[i], "--");
    for (int i = 0; i < 4; i++) rows[i] = (tm_option){.text = labels[i], .kind = TM_OPTION_TEXT, .content = values[i]};
    int percent = kimi_quota_percent(q);
    uint16_t color = percent < 50 ? COLOR_SUCCESS : percent < 80 ? COLOR_WARNING : COLOR_DANGER;
    ui_progress(UI_MARGIN, 2, LCD_WIDTH - 2 * UI_MARGIN, 4, percent, q->valid ? color : COLOR_MUTED);
    ui_menu(10, LCD_HEIGHT - 10, 4, detail_selected, rows);
}
static void draw(void)
{
    if (detail >= 0) { draw_detail(); return; }
    static tm_option rows[ITEM_COUNT];
    static char values[3][32];
    const char *labels[] = {"Coding", "Window", "Total"};
    for (int i = 0; i < 3; i++) {
        const kimi_quota_t *q = quota(i);
        char reset[20];
        usage_reset_text(q->reset_at, time(NULL), reset, sizeof(reset));
        if (!q->valid) strcpy(values[i], "--");
        else if (i == TOTAL) snprintf(values[i], sizeof(values[i]), "%d%%%s", kimi_quota_percent(q), snapshot.stale ? " old" : "");
        else snprintf(values[i], sizeof(values[i]), "%d%% %s%s", kimi_quota_percent(q), reset, snapshot.stale ? " old" : "");
        rows[i] = (tm_option){.text = labels[i], .kind = TM_OPTION_TEXT, .content = values[i]};
    }
    const char *note = snapshot.note;
    if (!form.token[0]) note = "Configure token";
    else if (!snapshot.busy && shell_wifi()->policy.state != NET_ONLINE) note = "Connect Wi-Fi first";
    rows[REFRESH] = (tm_option){.text = "Refresh", .kind = TM_OPTION_TEXT, .content = note};
    rows[AUTO_REFRESH] = (tm_option){.text = "Auto refresh", .kind = TM_OPTION_SWITCH, .val = auto_refresh};
    rows[TOKEN] = (tm_option){.text = "Token", .kind = TM_OPTION_TEXT, .content = form.token[0] ? "********" : "(none)"};
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, ITEM_COUNT, selected, rows);
}
const app_t kimi_app = {.title = "Kimi Code", .init = init, .enter = enter, .tick = tick, .input = input, .draw = draw};
