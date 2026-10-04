#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../src/ui/KeyboardState.h"
#include "../src/services/MqttTypes.h"
#include "../src/hal/WifiSettings.h"
using hal::Key;
using Keyboard = ui::KeyboardState;
void move(Keyboard &k, Key key, int count) { while (count--) k.input(key); }
void keyboardTests() {
  Keyboard k;
  k.begin("", 3);
  k.input(Key::A); // a
  move(k, Key::Right, 1); k.input(Key::A); // b
  move(k, Key::Right, 1); k.input(Key::A); // c
  k.input(Key::A); // full: no extra byte
  assert(!strcmp(k.text(), "abc"));
  move(k, Key::Up, 1); // controls, column 2: DEL
  k.input(Key::A); assert(!strcmp(k.text(), "ab"));
  k.input(Key::Right);
  assert(k.input(Key::A) == Keyboard::Result::Accepted);
  assert(k.input(Key::B) == Keyboard::Result::Cancelled);
  k.begin("", 128);
  move(k, Key::Up, 1); k.input(Key::A); // shift
  assert(k.page() == 1);
  move(k, Key::Down, 1); k.input(Key::A); assert(!strcmp(k.text(), "A"));
  move(k, Key::Up, 1); k.input(Key::A); assert(k.page() == 2);
  assert(strlen(k.keys()) >= 40);
  char all[96] = {};
  for (int page = 0; page < 3; ++page) {
    for (int i = 0; i < 40; ++i) all[static_cast<unsigned>(k.keys()[i]) - 32] = 1;
    k.input(Key::A);
  }
  for (int c = 33; c <= 126; ++c) assert(all[c - 32]);
  k.begin("abcdef", 2); assert(!strcmp(k.text(), "ab"));
  k.begin("", 0); k.input(Key::A); assert(k.length() == 0);
  k.begin("", 128); k.input(Key::Left); assert(k.column() == 9);
  k.input(Key::Up); assert(k.row() == 4 && k.column() == 4);
  assert(k.input(Key::A) == Keyboard::Result::Cancelled);
}
void mqttTests() {
  mqtt::Config config;
  assert(!strcmp(config.host, "broker.emqx.io") && config.port == 1883);
  assert(!config.topic[0] && mqtt::validConfig(config)); // connect without a subscription
  strcpy(config.topic, "a/#/c"); assert(!mqtt::validConfig(config));
  strcpy(config.topic, "a/+"); assert(mqtt::validConfig(config));
  config.port = 0; assert(!mqtt::validConfig(config));
  assert(mqtt::validHost("192.168.1.5"));
  assert(mqtt::validHost("mqtt.local"));
  assert(!mqtt::validHost("mqtt://host"));
  assert(!mqtt::validHost(""));
  assert(mqtt::validTopic("a/+/c/#", true));
  assert(mqtt::validTopic("#", true));
  assert(!mqtt::validTopic("a/#/c", true));
  assert(!mqtt::validTopic("a/x+", true));
  assert(!mqtt::validTopic("a/+", false));
  assert(!mqtt::validTopic("", false));
  mqtt::MessageAssembler incoming;
  assert(!incoming.append("topic", 5, "abc", 3, 0, 6));
  assert(incoming.append("", 0, "def", 3, 3, 6));
  assert(!strcmp(incoming.topic(), "topic"));
  assert(!strcmp(incoming.payload(), "abcdef"));
  assert(!incoming.truncated());
  char large[200]; memset(large, 'x', sizeof(large));
  assert(!incoming.append("t", 1, large, 100, 0, 200));
  assert(incoming.append("", 0, large, 100, 100, 200));
  assert(strlen(incoming.payload()) == 128 && incoming.truncated());
  assert(incoming.append("empty", 5, "", 0, 0, 0));
  assert(!strcmp(incoming.payload(), ""));
  assert(!incoming.append("t", 1, "ab", 2, 0, 4));
  assert(!incoming.append("", 0, "d", 1, 3, 4)); // missing chunk rejected
  assert(!incoming.append("", 0, "cd", 2, 2, 4));
  assert(incoming.append("t", 1, "ok", 2, 0, 2)); // new message resets state
}
void wifiTests() {
  hal::wifi::Settings settings;
  assert(!settings.valid());
  strcpy(settings.ssid, "saved-network");
  assert(settings.valid()); // open network: an empty password is valid
  memset(settings.ssid, 's', sizeof(settings.ssid));
  assert(!settings.valid()); // malformed NVS blob must not be read as an unbounded string
  settings.ssid[32] = 0;
  assert(settings.valid());
  memset(settings.password, 'p', sizeof(settings.password));
  assert(!settings.valid());
  settings.password[63] = 0;
  assert(settings.valid()); // largest supported SSID and password
}
int main() { keyboardTests(); mqttTests(); wifiTests(); puts("Keyboard, MQTT and Wi-Fi settings checks passed"); }
