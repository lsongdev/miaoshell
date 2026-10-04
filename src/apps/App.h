#pragma once
#include <Adafruit_GFX.h>
#include "../hal/Key.h"

struct App {
  const char *title;
  void (*enter)();
  void (*leave)();
  bool (*input)(hal::Key); // true consumes the key, including nested Back.
  bool (*longBack)();
  void (*update)(uint32_t);
  void (*draw)(Adafruit_GFX &);
};
namespace apps {
extern const App wifi, sensors, sound, buttons, system, mqtt;
}
