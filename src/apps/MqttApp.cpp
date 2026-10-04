#include "App.h"
#include "../hal/Wifi.h"
#include "../services/MqttClient.h"
#include "../ui/Keyboard.h"
#include <Preferences.h>
#include <stdlib.h>
namespace {
enum class Edit { Broker, Port, User, Password, Topic, Message };
mqtt::Config config;
char topic[97] = "test", message[129] = "hi";
String serverAddress, feedback;
uint32_t feedbackExpires = 0;
int selected = 0;
bool loaded = false, sessionView = false;
Edit editing = Edit::Broker;
String savedString(Preferences &prefs, const char *key, const char *fallback = "") {
  return prefs.isKey(key) ? prefs.getString(key) : String(fallback);
}
void load() {
  if (loaded) return;
  loaded = true;
  Preferences prefs;
  if (!prefs.begin("mqtt", false)) return;
  String host = savedString(prefs, "host", "broker.emqx.io");
  if (!host.length()) host = "broker.emqx.io";
  host.toCharArray(config.host, sizeof(config.host));
  config.port = prefs.isKey("port") ? prefs.getUShort("port") : 1883;
  savedString(prefs, "user").toCharArray(config.username, sizeof(config.username));
  savedString(prefs, "password").toCharArray(config.password, sizeof(config.password));
  String savedTopic = savedString(prefs, "pub");
  const uint8_t formVersion = prefs.isKey("formVersion") ? prefs.getUChar("formVersion") : 0;
  if (formVersion < 3) {
    if (savedTopic == "xiaomiao/demo" || savedTopic.isEmpty()) {
      savedTopic = "test";
      prefs.putString("pub", savedTopic);
    }
    prefs.putUChar("formVersion", 3);
  }
  savedTopic.toCharArray(topic, sizeof(topic));
  savedString(prefs, "message", "hi").toCharArray(message, sizeof(message));
  prefs.end();
}
void save() {
  Preferences prefs;
  if (!prefs.begin("mqtt", false)) return;
  prefs.putString("host", config.host); prefs.putUShort("port", config.port);
  prefs.putString("user", config.username); prefs.putString("password", config.password);
  prefs.putString("pub", topic); prefs.putString("message", message);
  prefs.end();
}
void notify(const String &text) { feedback = text; feedbackExpires = millis() + 2500; }
String shorten(const String &text, unsigned limit) {
  return text.length() > limit ? text.substring(0, limit - 3) + "..." : text;
}
void entered(bool accepted, const char *value) {
  if (!accepted) return;
  switch (editing) {
    case Edit::Broker:
      if (!mqtt::validHost(value)) { notify("Invalid broker host"); return; }
      strlcpy(config.host, value, sizeof(config.host)); break;
    case Edit::Port: {
      char *end;
      const unsigned long port = strtoul(value, &end, 10);
      if (!value[0] || *end || port < 1 || port > 65535) { notify("Port: 1..65535"); return; }
      config.port = port; break;
    }
    case Edit::User: strlcpy(config.username, value, sizeof(config.username)); break;
    case Edit::Password: strlcpy(config.password, value, sizeof(config.password)); break;
    case Edit::Topic:
      if (value[0] && !mqtt::validTopic(value, false)) { notify("Invalid topic"); return; }
      strlcpy(topic, value, sizeof(topic)); break;
    case Edit::Message: strlcpy(message, value, sizeof(message)); break;
  }
  save();
}
void edit(Edit field, const char *title, const char *value, size_t limit) {
  editing = field;
  keyboard::open({title, value, limit, entered});
}
void synchronize() {
  const auto state = mqtt::snapshot();
  const bool connected = state.running && state.state == mqtt::State::Connected;
  if (connected != sessionView) {
    sessionView = connected;
    selected = 0; // Focus Topic after connecting.
    feedback = "";
  }
}
void enter() { load(); synchronize(); feedback = ""; }
void update(uint32_t) { synchronize(); }
bool longBack() {
  if (!mqtt::snapshot().running) return false;
  notify(mqtt::disconnect() ? "Disconnecting..." : "Queue full");
  return true;
}
bool input(hal::Key key) {
  synchronize();
  if (key == hal::Key::B) return false;
  const auto state = mqtt::snapshot();
  const int count = sessionView ? 3 : 5;
  if (!sessionView && state.running) selected = 4;
  else {
    if (key == hal::Key::Up) selected = (selected + count - 1) % count;
    if (key == hal::Key::Down) selected = (selected + 1) % count;
  }
  if (key != hal::Key::A && key != hal::Key::Right) return true;
  feedback = "";
  if (!sessionView) {
    switch (selected) {
      case 0: edit(Edit::Broker, "Broker host", config.host, 64); break;
      case 1: { const String port(config.port); edit(Edit::Port, "Broker port", port.c_str(), 5); break; }
      case 2: edit(Edit::User, "Username", config.username, 64); break;
      case 3: edit(Edit::Password, "MQTT password", config.password, 64); break;
      case 4:
        if (state.running) notify(mqtt::disconnect() ? "Connection cancelled" : "Queue full");
        else if (!hal::wifi::connected()) notify("Connect Wi-Fi first");
        else if (mqtt::connect(config)) {
          serverAddress = String(config.host) + ":" + String(config.port);
          save(); selected = 4;
        } else notify("Check server settings");
        break;
    }
  } else {
    switch (selected) {
      case 0: edit(Edit::Topic, "Topic", topic, 96); break;
      case 1: edit(Edit::Message, "Message", message, 128); break;
      case 2:
        if (!topic[0]) notify("Enter a topic first");
        else notify(mqtt::publish(topic, message) ? "Message queued" : "Unable to send");
        break;
    }
  }
  return true;
}
void field(Adafruit_GFX &g, int index, int y, const char *label, const String &value) {
  if (selected == index) g.drawRoundRect(3, y, 154, 17, 3, 1);
  g.setCursor(8, y + 5); g.print(label);
  const String displayValue = shorten(value, 15);
  g.setCursor(152 - displayValue.length() * 6, y + 5); g.print(displayValue);
}
void button(Adafruit_GFX &g, int index, int x, int y, int width, const char *label) {
  if (selected == index) {
    g.fillRoundRect(x, y, width, 18, 3, 1);
    g.setTextColor(0);
  } else g.drawRoundRect(x, y, width, 18, 3, 1);
  g.setCursor(x + (width - strlen(label) * 6) / 2, y + 5); g.print(label);
  g.setTextColor(1);
}
void draw(Adafruit_GFX &g) {
  const auto state = mqtt::snapshot();
  const bool showFeedback = feedback.length() && static_cast<int32_t>(feedbackExpires - millis()) > 0;
  if (!sessionView) {
    g.setCursor(6, 3); g.print(shorten(showFeedback ? feedback : String(state.note), 24));
    field(g, 0, 18, "Broker", config.host);
    field(g, 1, 35, "Port", String(config.port));
    field(g, 2, 52, "User", config.username);
    field(g, 3, 69, "Pass", config.password);
    button(g, 4, 6, 92, 148, state.running ? "Cancel" : "Connect");
  } else {
    g.setCursor(6, 3); g.print(shorten(serverAddress, 24));
    field(g, 0, 27, "Topic", topic);
    field(g, 1, 56, "Message", message);
    g.setCursor(6, 82); g.print(shorten(showFeedback ? feedback : String(state.note), 24));
    button(g, 2, 6, 92, 148, "Send");
  }
}
}
const App apps::mqtt = {"MQTT", enter, nullptr, input, longBack, update, draw};
