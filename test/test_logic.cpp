#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../src/ui/KeyboardState.h"
#include "../src/ui/BackButton.h"
#include "../src/hal/SensorMath.h"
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
void backButtonTests() {
  ui::BackButton back;
  using Event = ui::BackButton::Event;
  assert(back.update(false, 0) == Event::None);
  assert(back.update(true, 100) == Event::None);
  assert(back.update(true, 899) == Event::None);
  assert(back.update(false, 900) == Event::ShortPress);
  assert(back.update(false, 901) == Event::None);
  assert(back.update(true, 1000) == Event::None);
  assert(back.update(true, 1800) == Event::LongPress);
  assert(back.update(true, 2600) == Event::None); // Holding must not repeat.
  assert(back.update(false, 2601) == Event::None); // No short Back after long Back.
  assert(back.update(true, 2700) == Event::None);
  assert(back.update(false, 2720) == Event::ShortPress); // Next gesture is independent.
  assert(back.update(true, UINT32_MAX - 399) == Event::None);
  assert(back.update(true, 400) == Event::LongPress); // millis() rollover.
  assert(back.update(false, 401) == Event::None);
}
void sensorMathTests() {
  using namespace hal::sensorMath;
  const uint8_t negative[] = {0x80, 0x00}, positive[] = {0x7F, 0xFF};
  assert(signedWord(negative) == -32768 && signedWord(positive) == 32767);
  assert(fabsf(thermistorC(1.65f, 3.3f, 10000, 10000, 3950, true) - 25) < 0.01f);
  assert(thermistorC(1.0f, 3.3f, 10000, 10000, 3950, true) > 25);
  assert(thermistorC(2.0f, 3.3f, 10000, 10000, 3950, true) < 25);
  assert(thermistorC(1.0f, 3.3f, 10000, 10000, 3950, false) < 25);
  assert(isnan(thermistorC(0, 3.3f, 10000, 10000, 3950, true)));
  assert(isnan(thermistorC(3.3f, 3.3f, 10000, 10000, 3950, true)));
  assert(isnan(thermistorC(1.65f, 3.3f, 0, 10000, 3950, true)));
  assert(heading(1, 0) == 0);
  assert(fabsf(heading(0, 1) - 90) < 0.01f);
  assert(fabsf(heading(-1, 0) - 180) < 0.01f);
  assert(fabsf(heading(0, -1) - 270) < 0.01f);
  assert(isnan(heading(0, 0)) && isnan(heading(NAN, 1)));
  assert(heading(1, -1e-9f) >= 0 && heading(1, -1e-9f) < 360);
}
int main() {
  keyboardTests(); mqttTests(); wifiTests(); backButtonTests(); sensorMathTests();
  puts("Keyboard, MQTT, Wi-Fi, Back button and sensor math checks passed");
}
