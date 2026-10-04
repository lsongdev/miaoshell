#pragma once
#include <Arduino.h>
namespace hal { namespace wifi {
struct Network { String ssid; int rssi; bool secured; bool personal; };
enum class State { Disconnected, Connecting, Connected, Failed };
void begin();
void update(uint32_t now);
bool scan();
bool scanning();
bool scanFailed();
size_t count();
const Network &network(size_t index); // index < count(); snapshot owned by HAL.
enum class ConfigureResult { Started, Busy, Invalid, SaveFailed };
ConfigureResult configure(const String &ssid, const String &password);
String configuredSsid();
void disconnect();
State state();
bool connected();
String ssid();
String ip();
int rssi();
}}
