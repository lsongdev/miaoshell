#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display.h"
#include "services/mqtt_service.h"

#define BUSY "MQTT busy, try again"
#define VALUE_X 58

typedef enum { SETUP_HOST, SETUP_PORT, SETUP_USER, SETUP_PASSWORD, SETUP_CONNECT, SETUP_COUNT } setup_item_t;
typedef enum { SESSION_TOPIC, SESSION_MESSAGE, SESSION_PUBLISH, SESSION_DISCONNECT, SESSION_COUNT } session_item_t;

static mqtt_settings_t form;
static mqtt_snapshot_t mqtt;
static bool session_view;   /* Connected: publish page, otherwise broker setup. */
static int selected;

static void save(const mqtt_settings_t *next)
{
    if (!mqtt_settings_valid(next)) shell_notify("Invalid broker or topic");
    else if (mqtt_settings_save(next) != ESP_OK) shell_notify("Could not save settings");
    else form = *next;
}

#define TEXT_SETTER(name, field)                                     \
    static void name(const char *value)                              \
    {                                                                \
        mqtt_settings_t next = form;                                 \
        snprintf(next.field, sizeof(next.field), "%s", value);       \
        save(&next);                                                 \
    }
TEXT_SETTER(set_host, host)
TEXT_SETTER(set_user, username)
TEXT_SETTER(set_password, password)
TEXT_SETTER(set_topic, topic)
TEXT_SETTER(set_message, message)

static void set_port(const char *value)
{
    char *end;
    unsigned long port = strtoul(value, &end, 10);
    if (!value[0] || *end || port < 1 || port > 65535) {
        shell_notify("Port must be 1-65535");
        return;
    }
    mqtt_settings_t next = form;
    next.port = (uint16_t)port;
    save(&next);
}

static void toggle_connection(void)
{
    if (mqtt.running) shell_notify(mqtt_service_disconnect() ? "Disconnecting..." : BUSY);
    else if (shell_wifi()->policy.state != NET_ONLINE) shell_notify("Connect Wi-Fi first");
    else shell_notify(mqtt_service_connect(&form) ? "Connecting..." : BUSY);
}

static void setup_action(int item)
{
    char port[6];
    switch (item) {
    case SETUP_HOST: shell_edit("Broker host", form.host, sizeof(form.host) - 1, false, set_host); break;
    case SETUP_PORT:
        snprintf(port, sizeof(port), "%u", form.port);
        shell_edit("Broker port", port, 5, false, set_port);
        break;
    case SETUP_USER: shell_edit("Username", form.username, sizeof(form.username) - 1, false, set_user); break;
    case SETUP_PASSWORD:
        shell_edit("Password", form.password, sizeof(form.password) - 1, true, set_password);
        break;
    case SETUP_CONNECT: toggle_connection(); break;
    }
}

static void session_action(int item)
{
    switch (item) {
    case SESSION_TOPIC: shell_edit("Topic", form.topic, sizeof(form.topic) - 1, false, set_topic); break;
    case SESSION_MESSAGE:
        shell_edit("Message", form.message, sizeof(form.message) - 1, false, set_message);
        break;
    case SESSION_PUBLISH:
        shell_notify(mqtt_service_publish(form.topic, form.message) ? "Publishing..." : BUSY);
        break;
    case SESSION_DISCONNECT: toggle_connection(); break;
    }
}

static void init(void) { mqtt_settings_load(&form); }

static void enter(void)
{
    mqtt_service_snapshot(&mqtt);
    session_view = mqtt.connected;
    selected = 0;
}

static void tick(uint32_t now)
{
    (void)now;
    mqtt_service_snapshot(&mqtt);
    if (mqtt.connected != session_view) {
        session_view = mqtt.connected;
        selected = 0;
    }
}

static bool input(shell_key_t key)
{
    if (key == KEY_B) return false;
    int count = session_view ? SESSION_COUNT : SETUP_COUNT;
    /* While a connection attempt runs, only "Cancel" is available. */
    if (!session_view && mqtt.running) {
        selected = SETUP_CONNECT;
    } else {
        if (key == KEY_UP) selected = (selected + count - 1) % count;
        if (key == KEY_DOWN) selected = (selected + 1) % count;
    }
    if (key == KEY_A || key == KEY_RIGHT) {
        if (session_view) session_action(selected);
        else setup_action(selected);
    }
    return true;
}

static bool back_long(void)
{
    if (!mqtt.running) return false;
    shell_notify(mqtt_service_disconnect() ? "Disconnecting..." : BUSY);
    return true;
}

static void field_row(const ui_row_t *row, const char *label, const char *value, bool secret)
{
    display_text(row->x + 6, row->y + 4, row->muted, 1, label);
    bool empty = !value[0];
    uint16_t color = empty && !row->selected ? COLOR_MUTED : row->fg;
    const char *shown = empty ? "(none)" : secret ? "********" : value;
    display_text_fit(VALUE_X, row->y + 4, row->x + row->w - 6 - VALUE_X, color, 1, shown);
}

static void action_row(const ui_row_t *row, const char *label, uint16_t color)
{
    ui_row_label(row, row->selected ? row->fg : color, label);
}

static void draw_setup_row(int index, const ui_row_t *row, void *ctx)
{
    (void)ctx;
    char port[6];
    switch (index) {
    case SETUP_HOST: field_row(row, "Broker", form.host, false); break;
    case SETUP_PORT:
        snprintf(port, sizeof(port), "%u", form.port);
        field_row(row, "Port", port, false);
        break;
    case SETUP_USER: field_row(row, "User", form.username, false); break;
    case SETUP_PASSWORD: field_row(row, "Pass", form.password, true); break;
    case SETUP_CONNECT:
        action_row(row, mqtt.running ? "Cancel" : "Connect", mqtt.running ? COLOR_DANGER : COLOR_ACCENT);
        break;
    }
}

static void draw_session_row(int index, const ui_row_t *row, void *ctx)
{
    (void)ctx;
    switch (index) {
    case SESSION_TOPIC: field_row(row, "Topic", form.topic, false); break;
    case SESSION_MESSAGE: field_row(row, "Message", form.message, false); break;
    case SESSION_PUBLISH: action_row(row, "Publish", COLOR_ACCENT); break;
    case SESSION_DISCONNECT: action_row(row, "Disconnect", COLOR_DANGER); break;
    }
}

static void draw(void)
{
    uint16_t dot = mqtt.connected ? COLOR_SUCCESS : mqtt.running ? COLOR_WARNING : COLOR_MUTED;
    ui_status_line(UI_CONTENT_Y, dot, mqtt.note);
    if (session_view) {
        char broker[80];
        snprintf(broker, sizeof(broker), "%s:%u", form.host, form.port);
        display_text_fit(UI_MARGIN + 9, UI_CONTENT_Y + 12, LCD_WIDTH - UI_MARGIN * 2 - 9,
                         COLOR_MUTED, 1, broker);
        ui_divider(41);
        ui_list(44, SESSION_COUNT, SESSION_COUNT, selected, draw_session_row, NULL);
    } else {
        ui_divider(30);
        ui_list(33, SETUP_COUNT, SETUP_COUNT, selected, draw_setup_row, NULL);
    }
}

static const char *badge(void)
{
    mqtt_service_snapshot(&mqtt);
    return mqtt.connected ? "On" : mqtt.running ? "..." : "Off";
}

const app_t mqtt_app = {
    .title = "MQTT",
    .init = init,
    .enter = enter,
    .tick = tick,
    .input = input,
    .back_long = back_long,
    .draw = draw,
    .badge = badge,
};
