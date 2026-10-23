#pragma once

/* Select wiring once; applications depend on capabilities, not board names. */
#if (defined(BOARD_FOLOTOY) + defined(BOARD_MATRIXBIT) + defined(BOARD_M5STICKC) + defined(BOARD_M5STACK_CORE)) > 1
#error "Select only one MiaoShell board"
#endif

#if defined(BOARD_FOLOTOY)
#include "folotoy.h"
#elif defined(BOARD_MATRIXBIT)
#include "matrixbit.h"
#elif defined(BOARD_M5STICKC)
#include "m5stick_c.h"
#elif defined(BOARD_M5STACK_CORE)
#include "m5stack_core.h"
#else
#include "xiaomiao.h"
#endif

/* Layout and input policies are derived independently. */
#define LCD_HEIGHT_COMPACT (LCD_HEIGHT < 120)
#define BOARD_TWO_BUTTONS (BOARD_BUTTON_COUNT == 2)
#define BOARD_LIMITED_INPUT (BOARD_BUTTON_COUNT < 6)
#define BOARD_HAS_GAMES (!LCD_HEIGHT_COMPACT && !BOARD_TWO_BUTTONS)

/* XiaoMiao's backlight is not wired to a GPIO. */
#ifndef BOARD_HAS_BRIGHTNESS
#define BOARD_HAS_BRIGHTNESS 0
#endif
#ifndef DISPLAY_SAFE_INSET
#define DISPLAY_SAFE_INSET 0
#endif
#ifndef DISPLAY_SCALE
#define DISPLAY_SCALE 1
#endif

#ifndef PANEL_WIDTH
#define PANEL_WIDTH LCD_WIDTH
#endif
#ifndef PANEL_HEIGHT
#define PANEL_HEIGHT LCD_HEIGHT
#endif
