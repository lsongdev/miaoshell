#include <time.h>
#include "ui/shell.h"
#include "ui/network.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/hardware.h"

static void draw(void)
{
#if LCD_HEIGHT_COMPACT
    struct tm local;
    char time[9]="--:--:--", date[16]="Connect Wi-Fi";
    if (clock_read(&local)) {
        strftime(time,sizeof(time),"%H:%M:%S",&local);
        strftime(date,sizeof(date),"%Y-%m-%d",&local);
    }
    ui_text_center(UI_CONTENT_Y+4,COLOR_TEXT,2,time);
    ui_text_center(UI_CONTENT_Y+25,COLOR_MUTED,1,date);
#else
    struct tm local;
    if (clock_read(&local)) {
        char date[11], time[9], weekday[10];
        strftime(date, sizeof(date), "%Y-%m-%d", &local);
        strftime(time, sizeof(time), "%H:%M:%S", &local);
        strftime(weekday, sizeof(weekday), "%A", &local);
        ui_text_center(UI_LAYOUT_Y(30), COLOR_MUTED, 1, date);
        ui_text_center_fit(UI_LAYOUT_Y(52), COLOR_TEXT, 3, time);
        ui_text_center(UI_LAYOUT_Y(87), COLOR_ACCENT, 1, weekday);
    } else {
        ui_text_center(UI_LAYOUT_Y(30), COLOR_MUTED, 1, "Time not synced");
        ui_text_center_fit(UI_LAYOUT_Y(52), COLOR_MUTED, 3, "--:--:--");
        ui_text_center(UI_LAYOUT_Y(87), COLOR_ACCENT, 1,
                       shell_wifi()->policy.state == NET_ONLINE ? "Waiting for NTP" : "Connect Wi-Fi");
    }
    ui_text_center(UI_LAYOUT_Y(109), COLOR_MUTED, 1, "UTC+8");
#endif
}

const app_t clock_app = {.title = "Clock", .draw = draw};
