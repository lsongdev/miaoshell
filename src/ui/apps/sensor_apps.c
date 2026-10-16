/* Native tinymenu live curves, sampled at 4 Hz while the page is open. */
#include <math.h>
#include "ui/app.h"
#include "ui/appearance.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/hardware.h"

#define SAMPLE_INTERVAL_MS 250
#define HISTORY_DEPTH 320
#define TEMP_MIN_C (-40.0f)
#define TEMP_MAX_C 125.0f

static tm_ui ui;
static tm_wave_page chart;
static tm_wave_data wave;
static int16_t history[HISTORY_DEPTH];
static uint8_t buffer[LCD_WIDTH * ((LCD_HEIGHT - UI_STATUS_H + 7) / 8)];
static uint32_t sampled, last_frame;
static unsigned revision;
static bool thermistor, valid;

static void start_curve(void)
{
    ui_context_init(&ui, buffer, LCD_HEIGHT - UI_STATUS_H);
    wave = (tm_wave_data){.text=thermistor ? "Temp C" : "Light %", .type=TM_WAVE_SOLID,
                          .data=history, .depth=HISTORY_DEPTH,
                          .decimals=thermistor ? TM_DECIMALS_1 : TM_DECIMALS_0,
                          .fixed_min=0, .fixed_max=thermistor ? 0 : 100};
    tm_wave_page_init(&chart, &ui, 1, &wave, NULL);
    chart.page.methods->in_para_init(&chart);
    revision = appearance_revision();
    last_frame = hardware_millis();
}

static void sample(uint32_t now)
{
    sensor_reading_t reading = sensor_read(thermistor);
    bool next_valid = thermistor ? isfinite(reading.celsius) && reading.celsius >= TEMP_MIN_C && reading.celsius <= TEMP_MAX_C
        : isfinite(reading.volts) && reading.raw >= 0 && reading.raw <= 4095 && reading.level >= 0 && reading.level <= 100;
    sampled = now;
    if (next_valid) {
        /* A sensor failure is a gap, not a zero-degree sample or a line across missing data. */
        if (!valid) start_curve();
        tm_wave_page_push(&chart, 0, thermistor ? (int16_t)lroundf(reading.celsius * 10) : reading.level);
    }
    valid = next_valid;
}

static void enter(bool temperature)
{
    thermistor = temperature;
    valid = false;
    sample(hardware_millis());
}
static void enter_light(void) { enter(false); }
static void enter_thermometer(void) { enter(true); }

static void tick(uint32_t now)
{
    if (valid && wave.stopped) return;
    if (now - sampled >= SAMPLE_INTERVAL_MS) sample(now);
}

static bool input(shell_key_t key)
{
    if (key == KEY_B) return false;
    if (!valid) return true;
    static const tm_msg messages[] = {TM_MSG_UP, TM_MSG_DOWN, TM_MSG_LEFT, TM_MSG_RIGHT, TM_MSG_CLICK};
    if (key < KEY_B) tm_ui_send(&ui, messages[key]);
    return true;
}

static void draw(void)
{
    if (!valid) {
        static tm_option error[] = {
            {.text="", .mark='!'},
            {.text="Sensor out of range", .mark=' '},
        };
        error[0].text = thermistor ? "Temperature unavailable" : "Light unavailable";
        ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, 2, 0, error);
        return;
    }
    if (revision != appearance_revision()) {
        appearance_apply(&ui);
        revision = appearance_revision();
    }
    uint32_t now = hardware_millis(), elapsed = now - last_frame;
    last_frame = now;
    tm_ui_proc(&ui, elapsed > 1000 ? 1000 : elapsed);
    ui_bitmap(&ui.fb, UI_STATUS_H);
}

const app_t light_app = {.title="Light", .enter=enter_light, .tick=tick, .input=input, .draw=draw};
const app_t thermometer_app = {.title="Temp", .enter=enter_thermometer, .tick=tick, .input=input, .draw=draw};
