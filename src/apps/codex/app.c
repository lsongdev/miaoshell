#include <stdio.h>
#include <string.h>
#include <time.h>
#include "client.h"
#include "apps/shared/usage_view.h"
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/hardware.h"

enum { PRIMARY, SECONDARY, REVIEW_PRIMARY, REVIEW_SECONDARY, PLAN, CREDITS, REFRESH, AUTO_REFRESH, TOKEN, ACCOUNT, ITEM_COUNT };
static codex_settings_t form;
static codex_snapshot_t snapshot;
static int selected, detail = -1, detail_selected;
static bool auto_refresh = true, attempted;
static uint32_t last_attempt;
static const codex_window_t *window(int row)
{
    const codex_usage_t *u = &snapshot.usage;
    return row == PRIMARY ? &u->primary : row == SECONDARY ? &u->secondary : row == REVIEW_PRIMARY ? &u->review_primary : &u->review_secondary;
}
static bool visible(int row)
{
    return (row != REVIEW_PRIMARY && row != REVIEW_SECONDARY) || window(row)->valid;
}
static int move(int delta)
{
    int next = selected;
    do { next = ui_menu_move(next, ITEM_COUNT, delta); } while (!visible(next));
    return next;
}
static void refresh(uint32_t now, bool manual)
{
    codex_client_snapshot(&snapshot);
    if (snapshot.busy) return;
    if (!form.token[0] || !form.account[0]) { if (manual) shell_notify("Configure token and account"); return; }
    if (shell_wifi()->policy.state != NET_ONLINE) { if (manual) shell_notify("Connect Wi-Fi first"); return; }
    attempted = true; last_attempt = now;
    if (!codex_client_refresh(&form) && manual) shell_notify("Codex busy, try again");
    codex_client_snapshot(&snapshot);
}
static void save(const char *value, bool account)
{
    codex_settings_t next = form;
    size_t limit = account ? CODEX_ACCOUNT_MAX : CODEX_TOKEN_MAX;
    if (strlen(value) > limit) { shell_notify("Credential too long"); return; }
    if (account) snprintf(next.account, sizeof(next.account), "%s", value);
    else snprintf(next.token, sizeof(next.token), "%s", value);
    if (!codex_settings_valid(&next)) { shell_notify("Invalid credentials"); return; }
    if (codex_settings_save(&next) != ESP_OK) { shell_notify("Could not save credentials"); return; }
    form = next; codex_client_invalidate(); codex_client_snapshot(&snapshot); attempted = false;
}
static void set_token(const char *value) { save(value, false); }
static void set_account(const char *value) { save(value, true); }
static void init(void) { codex_settings_load(&form); }
static void enter(void)
{
    selected = !form.token[0] ? TOKEN : !form.account[0] ? ACCOUNT : PRIMARY;
    detail = -1; attempted = false; codex_client_snapshot(&snapshot);
}
static void tick(uint32_t now)
{
    codex_client_snapshot(&snapshot);
    if (!visible(selected)) selected = REFRESH;
    if (!attempted || (auto_refresh && now - last_attempt >= CODEX_REFRESH_MS)) refresh(now, false);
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
    if (key == KEY_UP) selected = move(-1);
    if (key == KEY_DOWN) selected = move(1);
    if (key == KEY_A || key == KEY_RIGHT) {
        if (selected <= REVIEW_SECONDARY) { detail = selected; detail_selected = 0; }
        else if (selected == REFRESH) refresh(hardware_millis(), true);
        else if (selected == AUTO_REFRESH) auto_refresh = !auto_refresh;
        else if (selected == TOKEN) shell_edit("Codex token", form.token, CODEX_TOKEN_MAX, set_token);
        else if (selected == ACCOUNT) shell_edit("Account ID", form.account, CODEX_ACCOUNT_MAX, set_account);
    }
    return true;
}
static void draw_detail(void)
{
    const codex_window_t *w = window(detail);
    static char values[4][32];
    static tm_option rows[4];
    const char *labels[] = {"Used", "Remaining", "Reset in", "Window"};
    if (w->valid) {
        snprintf(values[0], sizeof(values[0]), "%.1f%%", w->used_percent);
        snprintf(values[1], sizeof(values[1]), "%.1f%%", 100 - w->used_percent);
        usage_reset_text(w->reset_at, time(NULL), values[2], sizeof(values[2]));
        codex_window_period(w->period_seconds, values[3], sizeof(values[3]));
    } else for (int i = 0; i < 4; i++) strcpy(values[i], "--");
    for (int i = 0; i < 4; i++) rows[i] = (tm_option){.text = labels[i], .kind = TM_OPTION_TEXT, .content = values[i]};
    int percent = (int)w->used_percent;
    uint16_t color = percent < 50 ? COLOR_SUCCESS : percent < 80 ? COLOR_WARNING : COLOR_DANGER;
    ui_progress(UI_MARGIN, 2, LCD_WIDTH - 2 * UI_MARGIN, 4, percent, w->valid ? color : COLOR_MUTED);
    ui_menu(10, LCD_HEIGHT - 10, 4, detail_selected, rows);
}
static void draw(void)
{
    if (detail >= 0) { draw_detail(); return; }
    static tm_option rows[ITEM_COUNT];
    static char values[4][40], labels[4][24];
    const char *defaults[] = {"Primary", "Secondary", "Review", "Review extra"};
    for (int i = 0; i < 4; i++) {
        const codex_window_t *w = window(i);
        char reset[20], period[16];
        usage_reset_text(w->reset_at, time(NULL), reset, sizeof(reset));
        codex_window_period(w->period_seconds, period, sizeof(period));
        if (w->valid && w->period_seconds) snprintf(labels[i], sizeof(labels[i]), "%s %s", i < 2 ? "Limit" : "Review", period);
        else snprintf(labels[i], sizeof(labels[i]), "%s", defaults[i]);
        if (!w->valid) strcpy(values[i], "--");
        else snprintf(values[i], sizeof(values[i]), "%.0f%% %s%s", w->used_percent, reset, snapshot.stale ? " old" : "");
        rows[i] = (tm_option){.text = labels[i], .kind = TM_OPTION_TEXT, .content = values[i]};
    }
    rows[PLAN] = (tm_option){.text = "Plan", .kind = TM_OPTION_TEXT, .content = snapshot.usage.plan[0] ? snapshot.usage.plan : "--"};
    rows[CREDITS] = (tm_option){.text = "Credits", .kind = TM_OPTION_TEXT, .content = snapshot.usage.unlimited_credits ? "Unlimited" : snapshot.usage.credits_valid ? snapshot.usage.credits : "--"};
    const char *note = snapshot.note;
    if (!form.token[0] || !form.account[0]) note = "Configure credentials";
    else if (!snapshot.busy && shell_wifi()->policy.state != NET_ONLINE) note = "Connect Wi-Fi first";
    rows[REFRESH] = (tm_option){.text = "Refresh", .kind = TM_OPTION_TEXT, .content = note};
    rows[AUTO_REFRESH] = (tm_option){.text = "Auto refresh", .kind = TM_OPTION_SWITCH, .val = auto_refresh};
    rows[TOKEN] = (tm_option){.text = "Token", .kind = TM_OPTION_TEXT, .content = form.token[0] ? "********" : "(none)"};
    rows[ACCOUNT] = (tm_option){.text = "Account ID", .kind = TM_OPTION_TEXT, .content = form.account[0] ? "Configured" : "(none)"};
    static tm_option shown[ITEM_COUNT];
    int count = 0, cursor = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (!visible(i)) continue;
        if (i == selected) cursor = count;
        shown[count++] = rows[i];
    }
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, count, cursor, shown);
}
const app_t codex_app = {.title = "Codex Usage", .init = init, .enter = enter, .tick = tick, .input = input, .draw = draw};
