#include "appearance.h"
#include "nvs.h"
#include <string.h>

static tm_ui_params params;
static tm_menu_layout home_layout = TM_MENU_TILE;
static bool initialized;
static unsigned revision;

/* Store fields, not tinymenu's structs, so padding and enum widths stay private. */
typedef struct {
    uint8_t version, animate, transition, highlight, switches, layout, radius, full_row, wrap;
    uint8_t dim[TM_POPUP_BLUR_COUNT];
    uint16_t motion[TM_ANI_COUNT];
} appearance_record;

static void defaults(void)
{
    params = tm_default_params;
    home_layout = TM_MENU_TILE;
    initialized = true;
}

const tm_ui_params *appearance_params(void)
{
    if (!initialized) defaults();
    return &params;
}
tm_menu_layout appearance_home_layout(void) { (void)appearance_params(); return home_layout; }
unsigned appearance_revision(void) { return revision; }
void appearance_apply(tm_ui *ui) { ui->params = *appearance_params(); tm_ui_invalidate(ui); }

void appearance_load(void)
{
    defaults();
    revision++;
    nvs_handle_t handle;
    if (nvs_open("appearance", NVS_READONLY, &handle) != ESP_OK) return;
    appearance_record record = {0};
    size_t size = sizeof(record);
    esp_err_t err = nvs_get_blob(handle, "style", &record, &size);
    nvs_close(handle);
    if (err != ESP_OK || size != sizeof(record) || record.version != 1 ||
        record.animate > 1 || record.transition > TM_TRANSITION_CASCADE ||
        record.highlight > TM_HIGHLIGHT_CORNERS || record.switches > TM_SWITCH_LOOK_SWITCH ||
        record.layout > TM_MENU_ICON_LIST || record.full_row > 1 || record.wrap > 1) return;
    for (int i = 0; i < TM_POPUP_BLUR_COUNT; i++) if (record.dim[i] > TM_BLUR_4) return;
    for (int i = 0; i < TM_ANI_COUNT; i++) if (record.motion[i] > 500) return;
    params.style.animate = record.animate;
    params.style.transition = record.transition;
    params.style.highlight = record.highlight;
    params.style.switch_look = record.switches;
    params.style.radius = record.radius;
    params.style.highlight_width = record.full_row ? TM_HIGHLIGHT_FULL_ROW : TM_HIGHLIGHT_FIT_TEXT;
    for (int i = 0; i < TM_LOOP_COUNT; i++) params.loop_param[i] = record.wrap;
    for (int i = 0; i < TM_POPUP_BLUR_COUNT; i++) params.winbgblur_param[i] = record.dim[i];
    memcpy(params.ani_param, record.motion, sizeof(record.motion));
    home_layout = record.layout;
}

bool appearance_save(const tm_ui_params *next, tm_menu_layout layout)
{
    params = *next;
    home_layout = layout;
    initialized = true;
    revision++;
    appearance_record record = {
        .version = 1, .animate = params.style.animate, .transition = params.style.transition,
        .highlight = params.style.highlight, .switches = params.style.switch_look,
        .layout = layout, .radius = params.style.radius,
        .full_row = params.style.highlight_width == TM_HIGHLIGHT_FULL_ROW,
        .wrap = params.loop_param[TM_LOOP_LIST],
    };
    for (int i = 0; i < TM_POPUP_BLUR_COUNT; i++) record.dim[i] = params.winbgblur_param[i];
    memcpy(record.motion, params.ani_param, sizeof(record.motion));
    nvs_handle_t handle;
    if (nvs_open("appearance", NVS_READWRITE, &handle) != ESP_OK) return false;
    esp_err_t err = nvs_set_blob(handle, "style", &record, sizeof(record));
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err == ESP_OK;
}
