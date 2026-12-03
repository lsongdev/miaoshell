#include <stdio.h>
#include <string.h>
#include "client.h"
#include "endpoint.h"
#include "history.h"
#include "obd_protocol.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "nvs.h"
#include "ui/network.h"
#include "ui/shell.h"
#include "ui/theme.h"
#include "ui/widgets.h"

typedef enum { SETUP, LIVE, DETAIL, CURVE } page_t;
enum { HOST, PORT, CONNECT, SETUP_COUNT };
enum { SERVER, FIRST_READING };
enum { ListY = 14 };

static obd_endpoint_t endpoint = {.host = "192.168.2.111", .port = 35000};
static obd_snapshot_t vehicle;
static page_t page;
static int setup_row, live_row, detail_index;
static bool running, discovery_incomplete;
static obd_watch_t visible;
static uint8_t metric_indices[MetricCount];
static int metric_count;

static void init(void)
{
    nvs_handle_t nvs;
    if (nvs_open("obd", NVS_READONLY, &nvs) != ESP_OK) return;
    obd_endpoint_t saved;
    size_t size = sizeof(saved);
    if (nvs_get_blob(nvs, "endpoint", &saved, &size) == ESP_OK && size == sizeof(saved) &&
        saved.port && memchr(saved.host, 0, sizeof(saved.host)) &&
        (!saved.host[0] || endpoint_host_valid(saved.host))) {
        endpoint.port = saved.port;
        if (saved.host[0]) memcpy(endpoint.host, saved.host, sizeof(endpoint.host));
    }
    nvs_close(nvs);
}

static void save(const obd_endpoint_t *next)
{
    nvs_handle_t nvs;
    esp_err_t result = nvs_open("obd", NVS_READWRITE, &nvs);
    if (result == ESP_OK) {
        result = nvs_set_blob(nvs, "endpoint", next, sizeof(*next));
        if (result == ESP_OK) result = nvs_commit(nvs);
        nvs_close(nvs);
    }
    if (result == ESP_OK) endpoint = *next;
    else shell_notify("OBD settings not saved");
}

static void set_host(const char *host)
{
    if (!endpoint_host_valid(host)) {
        shell_notify("Invalid adapter host");
        return;
    }
    obd_endpoint_t next = endpoint;
    snprintf(next.host, sizeof(next.host), "%s", host);
    save(&next);
}

static void set_port(const char *text)
{
    unsigned port = 0;
    for (const char *p = text; *p; ++p) {
        if (*p < '0' || *p > '9' || port > 6553) {
            port = 0;
            break;
        }
        port = port * 10 + (*p - '0');
    }
    if (!port || port > 65535) {
        shell_notify("Port must be 1-65535");
        return;
    }
    obd_endpoint_t next = endpoint;
    next.port = (uint16_t)port;
    save(&next);
}

static bool online(void) { return shell_wifi()->policy.state == NET_ONLINE; }

static void open_metric(unsigned index)
{
    detail_index = index;
    page = metric_definitions[index].kind == OBD_SCALAR ? CURVE : DETAIL;
    if (page == CURVE) obd_history_select(index, hardware_millis());
}

static void update_watch(void)
{
    if (page == LIVE) {
        obd_client_watch(online(), &visible);
    } else {
        obd_watch_t selected = {0};
        if (page == DETAIL || page == CURVE) obd_watch_add(&selected, detail_index);
        obd_client_watch(online(), &selected);
    }
}

static void build_live_list(void)
{
    metric_count = 0;
    discovery_incomplete = false;
    for (unsigned i = 0; i < MetricCount; ++i) {
        if (vehicle.support[i] == OBD_SUPPORT_YES) metric_indices[metric_count++] = i;
        discovery_incomplete |= vehicle.support[i] == OBD_SUPPORT_UNKNOWN;
    }
    visible = (obd_watch_t){0};
    live_row = metric_count ? FIRST_READING : SERVER;
}

static int disconnect_row(void)
{
    return FIRST_READING + (metric_count ? metric_count : 1);
}

static void enter(void)
{
    page = SETUP;
    setup_row = HOST;
}

static void leave(void)
{
    if (running) obd_client_stop();
    running = false;
}

static void stop(int row)
{
    leave();
    page = SETUP;
    setup_row = row;
}

static bool back_long(void)
{
    if (!running) return false;
    stop(HOST);
    return true;
}

static void suspend(void) { obd_client_watch(online(), NULL); }

static void tick(uint32_t now)
{
    if (!running) return;
    obd_client_snapshot(&vehicle);
    bool connected = vehicle.status == OBD_READY || vehicle.status == OBD_NO_DATA;
    if (page == SETUP && connected) {
        page = LIVE;
        build_live_list();
    } else if (page != SETUP && !connected) {
        page = SETUP;
        setup_row = CONNECT;
    }
    const Reading *overview = connected && page == LIVE ? vehicle.readings : NULL;
    const Reading *selected = connected && page == CURVE ? &vehicle.readings[detail_index] : NULL;
    obd_history_update(now, overview, detail_index, selected);
    update_watch();
}

static void setup_action(void)
{
    char port[6];
    switch (setup_row) {
    case HOST:
        shell_edit("Server host", endpoint.host, sizeof(endpoint.host) - 1, set_host);
        break;
    case PORT:
        snprintf(port, sizeof(port), "%u", endpoint.port);
        shell_edit("Server port", port, sizeof(port) - 1, set_port);
        break;
    case CONNECT:
        if (running) stop(CONNECT);
        else if (!endpoint.host[0]) shell_notify("Set server host first");
        else if (!online()) shell_notify("Connect Wi-Fi first");
        else if (!obd_client_start(&endpoint, true)) shell_notify("OBD busy, try again");
        else {
            running = true;
            obd_history_reset(hardware_millis());
            obd_client_snapshot(&vehicle);
        }
        break;
    }
}

static bool input(shell_key_t key)
{
    if (key == KEY_B) {
        switch (page) {
        case SETUP:
            if (!running) return false;
            stop(CONNECT);
            break;
        case LIVE: stop(HOST); break;
        case DETAIL:
        case CURVE:
            page = LIVE;
            visible = (obd_watch_t){0};
            break;
        }
    } else if (key == KEY_UP || key == KEY_DOWN) {
        int delta = key == KEY_UP ? -1 : 1;
        if (page == SETUP && !running) setup_row = ui_menu_move(setup_row, SETUP_COUNT, delta);
        if (page == LIVE) live_row = ui_menu_move(live_row, disconnect_row() + 1, delta);
    } else if (key == KEY_A || key == KEY_RIGHT) {
        switch (page) {
        case SETUP: setup_action(); break;
        case LIVE:
            if (live_row == disconnect_row()) stop(HOST);
            else if (live_row >= FIRST_READING && live_row < FIRST_READING + metric_count)
                open_metric(metric_indices[live_row - FIRST_READING]);
            break;
        case DETAIL:
        case CURVE: break;
        }
    }
    if (running) update_watch();
    return true;
}

static void format_value(char *out, size_t size, unsigned index, const Reading *reading)
{
    const MetricDefinition *def = &metric_definitions[index];
    if (!reading_fresh(reading, hardware_millis())) snprintf(out, size, "--");
    else snprintf(out, size, "%.*f%s%s", def->precision, reading->value,
                  def->unit[0] ? " " : "", def->unit);
}

static void draw_setup(void)
{
    static tm_option items[SETUP_COUNT];
    static char port[6];
    static const char *const progress[] = {
        [OBD_STOPPED] = "", [OBD_WAIT_WIFI] = "No Wi-Fi",
        [OBD_CONNECTING] = "Connecting", [OBD_INITIALIZING] = "Init ELM327",
        [OBD_DISCOVERING] = "Find PIDs", [OBD_READY] = "",
        [OBD_NO_DATA] = "", [OBD_RETRYING] = "Retrying",
    };
    snprintf(port, sizeof(port), "%u", endpoint.port);
    const char *label = LCD_WIDTH < 128 && strspn(endpoint.host, "0123456789.") == strlen(endpoint.host)
        ? "IP" : "Host";
    items[HOST] = (tm_option){.text = label, .kind = TM_OPTION_TEXT, .content = endpoint.host};
    items[PORT] = (tm_option){.text = "Port", .kind = TM_OPTION_TEXT, .content = port};
    items[CONNECT] = (tm_option){.text = running ? "Cancel" : "Connect", .kind = TM_OPTION_TEXT,
                                 .content = running ? progress[vehicle.status] : ""};
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, SETUP_COUNT, setup_row, items);
}

static const char *metric_name(unsigned index)
{
    static const char *const labels[] = {"Engine RPM", "Speed", "Coolant", "Intake", "Engine load", "ECU volts"};
    return index < DashboardCount ? labels[index] : metric_definitions[index].name;
}

static void draw_live_list(void)
{
    static tm_option items[MetricCount + 2];
    static char values[MetricCount][24];
    static char server[sizeof(endpoint.host) + 6];
    snprintf(server, sizeof(server), "%s:%u", endpoint.host, endpoint.port);
    items[SERVER] = (tm_option){.text = LCD_WIDTH < 160 ? endpoint.host : server,
                                .mark = vehicle.status == OBD_NO_DATA ? '!' : '+'};
    for (int i = 0; i < metric_count; ++i) {
        unsigned index = metric_indices[i];
        const MetricDefinition *def = &metric_definitions[index];
        const Reading *reading = &vehicle.readings[index];
        if (def->kind != OBD_SCALAR && !def->unit[0] && reading_fresh(reading, hardware_millis()))
            obd_details(index, reading, values[i], sizeof(values[i]));
        else
            format_value(values[i], sizeof(values[i]), index, reading);
        items[FIRST_READING + i] = (tm_option){.text = metric_name(index), .kind = TM_OPTION_TEXT,
                                               .content = values[i]};
    }
    if (!metric_count)
        items[FIRST_READING] = (tm_option){.text = discovery_incomplete ? "PID list unavailable" : "No supported PIDs"};
    int disconnect = disconnect_row();
    items[disconnect] = (tm_option){.text = "Disconnect"};
    tm_list_range rows = ui_menu_with_viewport(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y,
                                                   disconnect + 1, live_row, items);
    visible = (obd_watch_t){0};
    for (int row = rows.first; row < rows.end; ++row)
        if (row >= FIRST_READING && row < FIRST_READING + metric_count)
            obd_watch_add(&visible, metric_indices[row - FIRST_READING]);
    update_watch();
}

static int draw_wrapped(int y, int bottom, uint16_t color, const char *text)
{
    enum { Columns = (LCD_WIDTH - 2 * UI_MARGIN) / DISPLAY_CHAR_WIDTH };
    char line[Columns + 1];
    while (*text && y + DISPLAY_CHAR_HEIGHT <= bottom) {
        size_t length = strlen(text);
        if (length > Columns) {
            length = Columns;
            while (length && text[length] != ' ') --length;
            if (!length) length = Columns;
        }
        memcpy(line, text, length);
        line[length] = 0;
        display_text(UI_MARGIN, y, color, 1, line);
        text += length;
        while (*text == ' ') ++text;
        y += 9;
    }
    return y;
}

static void draw_detail(void)
{
    const MetricDefinition *def = &metric_definitions[detail_index];
    const Reading *reading = &vehicle.readings[detail_index];
    char value[24], detail[96];
    int y = draw_wrapped(ListY, ListY + 18, COLOR_TEXT, def->name);
    if (!reading_fresh(reading, hardware_millis())) {
        display_printf(UI_MARGIN, y + 3, COLOR_TEXT, 1, "Waiting for PID %02X", def->pid);
        return;
    }
    obd_details(detail_index, reading, detail, sizeof(detail));
    if (def->unit[0]) {
        format_value(value, sizeof(value), detail_index, reading);
        ui_text_center(y + 1, COLOR_TEXT, 1, value);
        y += DISPLAY_CHAR_HEIGHT + 3;
    }
    draw_wrapped(y, LCD_HEIGHT, COLOR_TEXT, detail);
}

static void draw_curve(void)
{
    const MetricDefinition *def = &metric_definitions[detail_index];
    char value[24];
    format_value(value, sizeof(value), detail_index, &vehicle.readings[detail_index]);
    obd_history_draw(detail_index, def->precision, detail_index == RPM ? "RPM" : metric_name(detail_index), value);
}

static void draw(void)
{
    if (page == SETUP) {
        draw_setup();
        return;
    }
    if (page == LIVE) {
        draw_live_list();
        return;
    }
    if (page == CURVE) {
        draw_curve();
        return;
    }
    bool has_data = vehicle.status != OBD_NO_DATA;
    ui_status_line(UI_CONTENT_Y, has_data ? COLOR_SUCCESS : COLOR_WARNING,
                   has_data ? "Adapter ready" : "No vehicle data");
    draw_detail();
}

const app_t obd_app = {
    .title = "OBD",
    .init = init,
    .enter = enter,
    .leave = leave,
    .suspend = suspend,
    .tick = tick,
    .input = input,
    .back_long = back_long,
    .draw = draw,
};
