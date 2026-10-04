#pragma once
#include <Adafruit_GFX.h>
#include "KeyboardState.h"
namespace keyboard {
struct Request {
  const char *title;
  const char *initial;
  size_t maxLength;
  void (*complete)(bool accepted, const char *value);
};
void open(const Request &request);
bool active();
void input(hal::Key key);
void draw(Adafruit_GFX &g);
}
