#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "services/mqtt_service.h"

#define BUSY "MQTT busy, try again"

typedef enum { SETUP_HOST, SETUP_PORT, SETUP_USER, SETUP_PASSWORD, SETUP_CONNECT, SETUP_COUNT } setup_item_t;
typedef enum { SESSION_BROKER, SESSION_TOPIC, SESSION_MESSAGE, SESSION_PUBLISH, SESSION_DISCONNECT, SESSION_COUNT } session_item_t;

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
    if (mqtt.running) { if (!mqtt_service_disconnect()) shell_notify(BUSY); }
    else if (shell_wifi()->policy.state != NET_ONLINE) shell_notify("Connect Wi-Fi first");
    else if (!mqtt_service_connect(&form)) shell_notify(BUSY);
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
    case SESSION_BROKER: break;
    case SESSION_TOPIC: shell_edit("Topic", form.topic, sizeof(form.topic) - 1, false, set_topic); break;
    case SESSION_MESSAGE:
        shell_edit("Message", form.message, sizeof(form.message) - 1, false, set_message);
        break;
    case SESSION_PUBLISH:
        if (!mqtt_service_publish(form.topic, form.message)) shell_notify(BUSY);
        break;
    case SESSION_DISCONNECT: toggle_connection(); break;
    }
}

static void init(void) { mqtt_settings_load(&form); }

static void enter(void)
{
    mqtt_service_snapshot(&mqtt);
    session_view = mqtt.connected;
    selected = session_view ? SESSION_TOPIC : SETUP_HOST;
}

static void tick(uint32_t now)
{
    (void)now;
    mqtt_service_snapshot(&mqtt);
    if (mqtt.connected != session_view) {
        session_view = mqtt.connected;
        selected = session_view ? SESSION_TOPIC : SETUP_HOST;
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
        if (key == KEY_UP) selected = ui_menu_move(selected, count, -1);
        if (key == KEY_DOWN) selected = ui_menu_move(selected, count, 1);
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
    if (!mqtt_service_disconnect()) shell_notify(BUSY);
    return true;
}

static void draw(void)
{
    static tm_option setup[SETUP_COUNT], session[SESSION_COUNT];
    static char port[6], broker[80];
    snprintf(port, sizeof(port), "%u", form.port);
    setup[SETUP_HOST] = (tm_option){.text = "Broker", .kind = TM_OPTION_TEXT, .content = form.host};
    setup[SETUP_PORT] = (tm_option){.text = "Port", .kind = TM_OPTION_TEXT, .content = port};
    setup[SETUP_USER] = (tm_option){.text = "User", .kind = TM_OPTION_TEXT,
                                  .content = form.username[0] ? form.username : "(none)"};
    setup[SETUP_PASSWORD] = (tm_option){.text = "Pass", .kind = TM_OPTION_TEXT,
                                      .content = form.password[0] ? "********" : "(none)"};
    const char *connection_note = mqtt.note[0] && strcmp(mqtt.note, "Disconnected") && strcmp(mqtt.note, "Connected")
        ? mqtt.note : "";
    setup[SETUP_CONNECT] = (tm_option){.text = mqtt.running ? "Cancel" : "Connect",
                                      .kind = TM_OPTION_TEXT, .content = connection_note};
    snprintf(broker, sizeof(broker), "%s:%u", form.host, form.port);
    session[SESSION_BROKER] = (tm_option){.text = broker, .mark = '+'};
    session[SESSION_TOPIC] = (tm_option){.text = "Topic", .kind = TM_OPTION_TEXT, .content = form.topic};
    session[SESSION_MESSAGE] = (tm_option){.text = "Message", .kind = TM_OPTION_TEXT, .content = form.message};
    const char *publish_note = !strcmp(mqtt.note, "Publish acknowledged") ? "ACK received"
        : !strcmp(mqtt.note, "Waiting for publish ACK") ? "Waiting for ACK"
        : strcmp(mqtt.note, "Connected") ? mqtt.note : "";
    session[SESSION_PUBLISH] = (tm_option){.text = "Publish", .kind = TM_OPTION_TEXT, .content = publish_note};
    session[SESSION_DISCONNECT] = (tm_option){.text = "Disconnect"};
    ui_menu(UI_LIST_Y, LCD_HEIGHT - UI_LIST_Y, session_view ? SESSION_COUNT : SETUP_COUNT,
            selected, session_view ? session : setup);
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
