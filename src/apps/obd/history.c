#include "history.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "ui/appearance.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>

enum { HistoryLength = 60, BucketMs = 1000, ExtraSeries = DashboardCount, SeriesCount };
static float samples[SeriesCount][HistoryLength];
static unsigned head;
static uint32_t bucket_start;
static uint32_t latest[SeriesCount];
static int extra_metric;

static void clear_series(unsigned series, uint32_t now)
{
    for (unsigned i = 0; i < HistoryLength; ++i) samples[series][i] = NAN;
    latest[series] = now - 15000;
}

void obd_history_reset(uint32_t now)
{
    for (unsigned i = 0; i < SeriesCount; ++i) clear_series(i, now);
    head = 0;
    bucket_start = now;
    extra_metric = -1;
}

void obd_history_select(unsigned metric, uint32_t now)
{
    if (metric < DashboardCount || (int)metric == extra_metric) return;
    clear_series(ExtraSeries, now);
    extra_metric = metric;
}

static void record(unsigned series, const Reading *reading, uint32_t now)
{
    if (!reading_fresh(reading, now) || !isfinite(reading->value)) return;
    uint32_t age = now - reading->updated;
    if (age >= now - latest[series]) return;
    uint32_t into_bucket = now - bucket_start;
    /* A snapshot can cross a bucket boundary. Keep the original sample time. */
    unsigned back = age <= into_bucket ? 0 : (age - into_bucket + BucketMs - 1) / BucketMs;
    unsigned slot = (head + HistoryLength - back) % HistoryLength;
    samples[series][slot] = reading->value;
    latest[series] = reading->updated;
}

void obd_history_update(uint32_t now, const Reading *dashboard, int metric, const Reading *selected)
{
    uint32_t elapsed = (now - bucket_start) / BucketMs;
    if (elapsed >= HistoryLength) {
        for (unsigned i = 0; i < SeriesCount; ++i) clear_series(i, now);
        head = 0;
    } else {
        for (unsigned i = 0; i < elapsed; ++i) {
            head = (head + 1) % HistoryLength;
            for (unsigned series = 0; series < SeriesCount; ++series) samples[series][head] = NAN;
        }
    }
    bucket_start += elapsed * BucketMs;
    if (dashboard)
        for (unsigned i = 0; i < DashboardCount; ++i) record(i, &dashboard[i], now);
    if (selected && metric >= 0) {
        if (metric < DashboardCount) record(metric, selected, now);
        else if (metric == extra_metric) record(ExtraSeries, selected, now);
    }
}

enum {
    ChartY = 12,
    WaveHeight = LCD_HEIGHT - ChartY,
    WaveColumns = LCD_WIDTH - DEFAULT_WAVE_Y_AXIS_LABEL_WIDTH - 3,
    PlotBottom = WaveHeight - DISPLAY_CHAR_HEIGHT - DEFAULT_WAVE_BOX_D_S - DEFAULT_WAVE_TEXT_D_S,
};
static tm_ui ui;
static tm_wave_page chart;
static tm_wave_data wave;
static uint8_t buffer[LCD_WIDTH * ((WaveHeight + 7) / 8)];
static int16_t wave_samples[LCD_WIDTH];
static uint8_t wave_gaps[(LCD_WIDTH + 7) / 8];
static unsigned revision;
static uint32_t last_frame;

static unsigned prepare_wave(unsigned metric, unsigned precision)
{
    const float *series = samples[metric < DashboardCount ? metric : ExtraSeries];
    float low = 0, high = 0;
    bool found = false;
    for (unsigned i = 0; i < HistoryLength; ++i) {
        if (!isfinite(series[i])) continue;
        low = found ? fminf(low, series[i]) : series[i];
        high = found ? fmaxf(high, series[i]) : series[i];
        found = true;
    }

    unsigned exponent = metric == RPM ? 3 : 0;
    unsigned decimals = metric == RPM ? 1 : precision;
    float factor = metric == RPM ? 0.01f : 1.0f;
    if (metric != RPM)
        for (unsigned i = 0; i < decimals; ++i) factor *= 10;
    float magnitude = fmaxf(fabsf(low), fabsf(high));
    while (magnitude * factor > 29000) {
        factor *= 0.1f;
        if (decimals) --decimals;
        else ++exponent;
    }
    int lower = (int)floorf(low * factor), upper = (int)ceilf(high * factor);
    if (metric == RPM || metric == Speed) {
        int step = metric == RPM ? 5 : 20;
        lower = 0;
        int minimum_top = metric == RPM ? 20 : 40;
        upper = upper < minimum_top ? minimum_top : (upper + step - 1) / step * step;
    } else {
        int margin = 1 + (upper - lower) / 16;
        lower -= margin;
        upper += margin;
    }

    wave.fixed_min = lower;
    wave.fixed_max = upper;
    wave.decimals = (tm_decimals)decimals;
    for (unsigned x = 0; x < WaveColumns; ++x) {
        unsigned offset = x * HistoryLength / WaveColumns;
        float value = series[(head + 1 + offset) % HistoryLength];
        if (isfinite(value)) tm_wave_page_push(&chart, 0, (int16_t)lroundf(value * factor));
        else tm_wave_page_push_gap(&chart, 0);
    }
    return exponent;
}

void obd_history_draw(unsigned metric, unsigned precision, const char *name, const char *current)
{
    if (!chart.page.ui) {
        ui_context_init(&ui, buffer, WaveHeight);
        wave = (tm_wave_data){.text="", .type=TM_WAVE_SOLID, .data=wave_samples,
                              .gap_bits=wave_gaps, .depth=LCD_WIDTH, .fixed_max=1};
        tm_wave_page_init(&chart, &ui, 1, &wave, NULL);
        chart.page.methods->in_para_init(&chart);
        revision = appearance_revision();
        last_frame = hardware_millis();
    }
    if (revision != appearance_revision()) {
        appearance_apply(&ui);
        revision = appearance_revision();
    }

    unsigned exponent = prepare_wave(metric, precision);
    tm_ui_invalidate(&ui);
    uint32_t now = hardware_millis(), elapsed = now - last_frame;
    last_frame = now;
    tm_ui_proc(&ui, elapsed > 1000 ? 1000 : elapsed);

    tm_fb graph = ui.fb;
    graph.h = PlotBottom;
    ui_bitmap(&graph, ChartY);

    int value_x = LCD_WIDTH - UI_MARGIN - display_text_width(current, 1);
    display_text_fit(UI_MARGIN, 2, value_x - 2 * UI_MARGIN, COLOR_TEXT, 1, name);
    display_text(value_x, 2, COLOR_TEXT, 1, current);
    display_text(UI_MARGIN, LCD_HEIGHT - DISPLAY_CHAR_HEIGHT, COLOR_TEXT, 1, "-60s");
    display_text(WaveColumns - display_text_width("Now", 1), LCD_HEIGHT - DISPLAY_CHAR_HEIGHT,
                 COLOR_TEXT, 1, "Now");
    if (exponent) {
        char scale[16];
        if (metric == RPM) snprintf(scale, sizeof(scale), "krpm");
        else snprintf(scale, sizeof(scale), "x1e%u", exponent);
        display_text(LCD_WIDTH - display_text_width(scale, 1), LCD_HEIGHT - DISPLAY_CHAR_HEIGHT,
                     COLOR_TEXT, 1, scale);
    }
}
