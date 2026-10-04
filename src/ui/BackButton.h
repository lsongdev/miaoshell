#pragma once
#include <stdint.h>

namespace ui {
class BackButton {
public:
  enum class Event { None, ShortPress, LongPress };
  Event update(bool pressed, uint32_t now) {
    if (!pressed) {
      const bool shortPress = held_ && !longPress_;
      held_ = longPress_ = false;
      return shortPress ? Event::ShortPress : Event::None;
    }
    if (!held_) { held_ = true; pressedAt_ = now; }
    if (!longPress_ && now - pressedAt_ >= 800) {
      longPress_ = true;
      return Event::LongPress;
    }
    return Event::None;
  }
private:
  bool held_ = false, longPress_ = false;
  uint32_t pressedAt_ = 0;
};
}
