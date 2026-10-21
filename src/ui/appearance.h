#pragma once
#include <tinymenu.h>

/* Shared by home, application lists, settings and text editors. */
void appearance_load(void);
const tm_ui_params *appearance_params(void);
tm_menu_layout appearance_home_layout(void);
unsigned appearance_revision(void);
/* Applies immediately; false means persistence failed, not that the change was rejected. */
bool appearance_save(const tm_ui_params *params, tm_menu_layout layout);
void appearance_apply(tm_ui *ui);

/* Screen brightness, 10-100 % in steps of 10 (BOARD_HAS_BRIGHTNESS boards). */
#define BRIGHTNESS_MIN 10
#define BRIGHTNESS_STEP 10
uint8_t appearance_brightness(void);
/* Applies without saving, for a preview. */
void appearance_preview_brightness(uint8_t percent);
/* Applies and saves; false means persistence failed. */
bool appearance_save_brightness(uint8_t percent);
