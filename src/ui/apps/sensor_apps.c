/* Light and Thermometer: live ADC readings, refreshed four times a second. */
#include <math.h>
#include <stdio.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display.h"
#include "hal/hardware.h"

#define SAMPLE_INTERVAL_MS 250
#define TEMP_MIN_C (-40.0f)
#define TEMP_MAX_C 125.0f
/* Range covered by the thermometer bar. */
#define TEMP_BAR_LOW_C 0.0f
#define TEMP_BAR_HIGH_C 50.0f

static sensor_reading_t reading;
static uint32_t sampled;
static bool thermistor;

static void sample(uint32_t now)
{
    reading = sensor_read(thermistor);
    sampled = now;
}

static void enter_light(void) { thermistor = false; sample(hardware_millis()); }
static void enter_thermometer(void) { thermistor = true; sample(hardware_millis()); }

static void tick(uint32_t now)
{
    if (now - sampled >= SAMPLE_INTERVAL_MS) sample(now);
}

static void draw_details(int y)
{
    char value[16];
    snprintf(value, sizeof(value), "%d", reading.raw);
    ui_info_row(y, "ADC", value);
    snprintf(value, sizeof(value), "%.2f V", (double)reading.volts);
    ui_info_row(y + UI_LINE_H, "Voltage", value);
}

static void draw_light(void)
{
    char value[8];
    display_text(UI_MARGIN, 21, COLOR_MUTED, 1, "Ambient light");
    snprintf(value, sizeof(value), "%d%%", reading.level);
    ui_text_center(38, COLOR_TEXT, 3, value);
    ui_progress(UI_MARGIN, 70, LCD_WIDTH - UI_MARGIN * 2, 6, reading.level, COLOR_ACCENT);
    draw_details(86);
    display_text(UI_MARGIN, 114, COLOR_MUTED, 1, "Relative, not calibrated");
}

static void draw_thermometer(void)
{
    bool valid = isfinite(reading.celsius) && reading.celsius >= TEMP_MIN_C && reading.celsius <= TEMP_MAX_C;
    char value[12];
    if (valid) snprintf(value, sizeof(value), "%.1f", (double)reading.celsius);
    else snprintf(value, sizeof(value), "--.-");

    display_text(UI_MARGIN, 21, COLOR_MUTED, 1, "NTC temperature");
    /* Number, then a degree glyph and "C", centred as one unit. */
    int advance = DISPLAY_CHAR_WIDTH * 3;
    int width = display_text_width(value, 3) + 3 + advance + display_text_width("C", 3);
    int x = (LCD_WIDTH - width) / 2;
    uint16_t color = valid ? COLOR_TEXT : COLOR_MUTED;
    x = display_text(x, 38, color, 3, value);
    display_glyph(x, 38, color, 3, DISPLAY_GLYPH_DEGREE);
    display_text(x + advance, 38, color, 3, "C");

    int percent = valid ? (int)((reading.celsius - TEMP_BAR_LOW_C) * 100 / (TEMP_BAR_HIGH_C - TEMP_BAR_LOW_C)) : 0;
    ui_progress(UI_MARGIN, 70, LCD_WIDTH - UI_MARGIN * 2, 6, percent, COLOR_WARNING);
    draw_details(86);
    display_text(UI_MARGIN, 114, COLOR_MUTED, 1, valid ? "Estimate, not calibrated" : "Sensor out of range");
}

const app_t light_app = {
    .title = "Light",
    .enter = enter_light,
    .tick = tick,
    .draw = draw_light,
};

const app_t thermometer_app = {
    .title = "Temp",
    .enter = enter_thermometer,
    .tick = tick,
    .draw = draw_thermometer,
};
