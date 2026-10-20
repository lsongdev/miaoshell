#include "apps/app.h"
#include "apps/shared/sensor_view.h"

static void enter(void) { sensor_view_enter(true); }
const app_t thermometer_app = {
    .title = "Temp", .enter = enter, .resume = enter,
    .tick = sensor_view_tick, .input = sensor_view_input, .draw = sensor_view_draw,
};
