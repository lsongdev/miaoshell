#pragma once
#include <Adafruit_GFX.h>
#include "../hal/Key.h"

struct App {
  const char *title;
  void (*enter)();
  void (*leave)();
  bool (*input)(hal::Key); // true consumes the key, including nested Back.
  bool (*longBack)(); // true consumes long Back; otherwise Shell returns home.
  void (*update)(uint32_t);
  void (*draw)(Adafruit_GFX &);
};
namespace apps {
extern const App wifi, light, thermometer, compass, gyroscope, sound, buttons, mqtt, system, about;
}
