#pragma once
#include "MqttTypes.h"
namespace mqtt {
enum class State { Disconnected, Connecting, Connected, Error };
struct Snapshot {
  State state = State::Disconnected;
  bool running = false; // Includes connection attempts and automatic retries.
  char note[48] = "Disconnected";
  char topic[97] = {}, payload[129] = {};
  uint32_t received = 0, published = 0;
  bool truncated = false;
};
bool begin();
bool connect(const Config &config);
bool disconnect();
bool subscribe(const char *topic);
bool publish(const char *topic, const char *payload);
Snapshot snapshot();
}
