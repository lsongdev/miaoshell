#pragma once
#include <string.h>
namespace hal { namespace wifi {
struct Settings {
  char ssid[33] = {}, password[64] = {};
  bool valid() const {
    return memchr(ssid, 0, sizeof(ssid)) && memchr(password, 0, sizeof(password)) && ssid[0];
  }
};
static_assert(sizeof(Settings) == 97, "Wi-Fi NVS settings layout changed");
}}
