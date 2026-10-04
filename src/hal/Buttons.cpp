#include "Buttons.h"
#include <Arduino.h>
#include <BoardConfig.h>
namespace hal { namespace buttons {
namespace {
struct Button { bool raw = false, stable = false; uint32_t changed = 0; };
Button states[6];
}
void begin() {
  for (int i = 0; i < 6; ++i) {
    pinMode(board::buttons[i], board::buttons[i] >= 34 ? INPUT : INPUT_PULLUP);
    states[i].raw = states[i].stable = digitalRead(board::buttons[i]) == LOW;
  }
}
Key poll(uint32_t now) {
  Key event = Key::None;
  for (int i = 0; i < 6; ++i) {
    auto &b = states[i];
    const bool raw = digitalRead(board::buttons[i]) == LOW;
    if (raw != b.raw) { b.raw = raw; b.changed = now; }
    if (b.stable != b.raw && now - b.changed >= 12) {
      b.stable = b.raw;
      if (b.stable && event == Key::None) event = static_cast<Key>(i);
    }
  }
  return event;
}
bool pressed(Key key) {
  return static_cast<unsigned>(key) < 6 && states[static_cast<unsigned>(key)].stable;
}
int pin(Key key) { return static_cast<unsigned>(key) < 6 ? board::buttons[static_cast<unsigned>(key)] : -1; }
}}
