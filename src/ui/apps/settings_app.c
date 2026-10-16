#include "ui/app.h"
#include "ui/appearance.h"
#include "ui/widgets.h"
#include "ui/theme.h"
#include "hal/hardware.h"
#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
static tm_ui ui;
static uint8_t buffer[LCD_WIDTH * ((LCD_HEIGHT - UI_STATUS_H + 7) / 8)];
static tm_list_page settings, appearance;
static tm_list_popup choices;
static tm_value_popup motion;
static uint32_t last;
static tm_menu_layout layout;
static int choosing;

enum {
    TITLE, ANIMATE, TRANSITION, HIGHLIGHT, SWITCHES, HOME_AS, ROUNDED, FULL_ROW,
    LOOP, DIM, MOTION, CLASSIC, DEFAULT,
};
static tm_option root[] = {
    {.text = "[ Settings ]"}, {.text = "Wi-Fi", .kind = TM_OPTION_TEXT},
    {.text = "Appearance", .mark = '>'},
};
static tm_option options[] = {
    [TITLE] = {.text = "[ Appearance ]"},
    [ANIMATE] = {.text = "Animate", .kind = TM_OPTION_SWITCH},
    [TRANSITION] = {.text = "Pages", .kind = TM_OPTION_TEXT},
    [HIGHLIGHT] = {.text = "Highlight", .kind = TM_OPTION_TEXT},
    [SWITCHES] = {.text = "Switches", .kind = TM_OPTION_TEXT},
    [HOME_AS] = {.text = "Home as", .kind = TM_OPTION_TEXT},
    [ROUNDED] = {.text = "Rounded", .kind = TM_OPTION_SWITCH},
    [FULL_ROW] = {.text = "Full row", .kind = TM_OPTION_SWITCH},
    [LOOP] = {.text = "Wrap around", .kind = TM_OPTION_SWITCH},
    [DIM] = {.text = "Popup dim", .kind = TM_OPTION_TEXT},
    [MOTION] = {.text = "Motion ms", .kind = TM_OPTION_INT},
    [CLASSIC] = {.text = "Classic look", .mark = '*'},
    [DEFAULT] = {.text = "Default look", .mark = '*'},
};
static tm_option transitions[] = {{.text="Fade"}, {.text="Slide"}, {.text="Cascade"}};
static tm_option highlights[] = {{.text="Fill"}, {.text="Frame"}, {.text="Corners"}};
static tm_option switches[] = {{.text="Checkbox"}, {.text="Switch"}};
static tm_option layouts[] = {{.text="Tile"}, {.text="Grid"}, {.text="List"}};
static const tm_menu_layout home_layouts[] = {TM_MENU_TILE, TM_MENU_GRID, TM_MENU_ICON_LIST};
static tm_option dims[] = {{.text="None"}, {.text="Light"}, {.text="Half"}, {.text="Dark"}, {.text="Black"}};

static void refresh(void)
{
    tm_ui_params *p = &ui.params;
    options[ANIMATE].val = p->style.animate;
    options[TRANSITION].content = transitions[p->style.transition].text;
    options[HIGHLIGHT].content = highlights[p->style.highlight].text;
    options[SWITCHES].content = switches[p->style.switch_look].text;
    for (size_t i = 0; i < COUNT(layouts); i++)
        if (layout == home_layouts[i]) options[HOME_AS].content = layouts[i].text;
    options[ROUNDED].val = p->style.radius != 0;
    options[FULL_ROW].val = p->style.highlight_width == TM_HIGHLIGHT_FULL_ROW;
    options[LOOP].val = p->loop_param[TM_LOOP_LIST];
    options[DIM].content = dims[p->winbgblur_param[TM_POPUP_BLUR_VALUE]].text;
    options[MOTION].val = p->ani_param[TM_ANI_INDICATOR];
}

static void changed(void)
{
    refresh();
    if (!appearance_save(&ui.params, layout)) shell_notify("Appearance not saved");
}

static bool choice_event(const tm_page *page, tm_msg msg)
{
    (void)page;
    if (msg != TM_MSG_CLICK) return false;
    int value = choices.select_item;
    switch (choosing) {
    case TRANSITION: ui.params.style.transition = value; break;
    case HIGHLIGHT: ui.params.style.highlight = value; break;
    case SWITCHES: ui.params.style.switch_look = value; break;
    case HOME_AS: layout = home_layouts[value]; break;
    case DIM:
        for (int i = 0; i < TM_POPUP_BLUR_COUNT; i++) ui.params.winbgblur_param[i] = value;
        break;
    }
    changed();
    return false;
}

static void open_choices(int item, tm_option *items, size_t count)
{
    choosing = item;
    tm_list_popup_init(&choices, &ui, count, items, true, choice_event);
    for (size_t i = 0; i < count; i++)
        if (!strcmp(options[item].content, items[i].text)) tm_list_popup_select(&choices, i);
    tm_jump_to_page(&appearance, &choices);
}

static bool motion_event(const tm_page *page, tm_msg msg)
{
    (void)page;
    if (msg != TM_MSG_CLICK) return false;
    uint16_t ms = motion.val;
    ui.params.ani_param[TM_ANI_INDICATOR] = ms;
    ui.params.ani_param[TM_ANI_TILE] = ui.params.ani_param[TM_ANI_LIST] =
        ui.params.ani_param[TM_ANI_WAVE] = ui.params.ani_param[TM_ANI_POPUP] =
        ui.params.ani_param[TM_ANI_SLIDE] = ms * 2 / 3;
    changed();
    return false;
}

static bool appearance_event(const tm_page *page, tm_msg msg)
{
    if (msg != TM_MSG_CLICK) return false;
    int item = tm_menu_selected(page)->order;
    switch (item) {
    case TITLE: return true;
    case TRANSITION: open_choices(item, transitions, COUNT(transitions)); return false;
    case HIGHLIGHT: open_choices(item, highlights, COUNT(highlights)); return false;
    case SWITCHES: open_choices(item, switches, COUNT(switches)); return false;
    case HOME_AS: open_choices(item, layouts, COUNT(layouts)); return false;
    case DIM: open_choices(item, dims, COUNT(dims)); return false;
    case MOTION: tm_jump_to_page(&appearance, &motion); return false;
    case CLASSIC: tm_ui_set_preset(&ui, TM_PRESET_CLASSIC); break;
    case DEFAULT: tm_ui_set_preset(&ui, TM_PRESET_DEFAULT); break;
    default:
        ui.params.style.animate = options[ANIMATE].val;
        ui.params.style.radius = options[ROUNDED].val ? tm_default_params.style.radius : 0;
        ui.params.style.highlight_width = options[FULL_ROW].val ? TM_HIGHLIGHT_FULL_ROW : TM_HIGHLIGHT_FIT_TEXT;
        for (int i = 0; i < TM_LOOP_COUNT; i++) ui.params.loop_param[i] = options[LOOP].val;
        break;
    }
    changed();
    return false;
}

static bool root_event(const tm_page *page, tm_msg msg)
{
    if (msg != TM_MSG_CLICK) return false;
    switch (tm_menu_selected(page)->order) {
    case 1: shell_open_app(&wifi_app); break;
    case 2: tm_jump_to_page(&settings, &appearance); break;
    }
    return false;
}

static void enter(void)
{
    layout = appearance_home_layout();
    ui_context_init(&ui, buffer, LCD_HEIGHT - UI_STATUS_H);
    tm_list_page_init(&settings, &ui, COUNT(root), root, TM_LIST_NORMAL, root_event);
    tm_list_page_init(&appearance, &ui, COUNT(options), options, TM_LIST_NORMAL, appearance_event);
    tm_value_popup_init(&motion, &ui, NULL, 0, 0, 500, 25, true, true, motion_event);
    settings.page.methods->in_para_init(&settings);
    tm_list_page_select(&settings, 0);
    tm_list_page_select(&appearance, 0);
    refresh();
    last = hardware_millis();
}

static bool input(shell_key_t key)
{
    if (key == KEY_B && tm_ui_current_page(&ui) == &settings.page && ui.state == TM_STATE_PROC)
        return false;
    static const tm_msg messages[] = {TM_MSG_UP, TM_MSG_DOWN, TM_MSG_LEFT, TM_MSG_RIGHT, TM_MSG_CLICK, TM_MSG_RETURN};
    if (key < KEY_NONE) tm_ui_send(&ui, messages[key]);
    return true;
}

static void draw(void)
{
    uint32_t now = hardware_millis(), elapsed = now - last;
    last = now;
    const wifi_snapshot_t *wifi = shell_wifi();
    root[1].content = wifi->policy.state == NET_ONLINE ? "On" :
        wifi->policy.state == NET_FAILED ? "Error" : wifi->policy.state == NET_IDLE ? "Off" : "...";
    tm_ui_invalidate(&ui);
    tm_ui_proc(&ui, elapsed > 1000 ? 1000 : elapsed);
    ui_bitmap(&ui.fb, UI_STATUS_H);
}

const app_t settings_app = {.title="Settings", .enter=enter, .input=input, .draw=draw};
