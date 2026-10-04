#pragma once
#include <stddef.h>
#include <string.h>
#include "../hal/Key.h"

namespace ui {
// Pure input state; no display, credentials, or application navigation.
class KeyboardState {
public:
  enum class Result { Editing, Accepted, Cancelled };
  void begin(const char *initial, size_t limit) {
    limit_ = limit > 128 ? 128 : limit;
    length_ = strlen(initial);
    if (length_ > limit_) length_ = limit_;
    memcpy(text_, initial, length_);
    text_[length_] = '\0';
    row_ = column_ = page_ = 0;
  }
  Result input(hal::Key key) {
    if (key == hal::Key::B) return Result::Cancelled;
    if (key == hal::Key::Up) row_ = (row_ + 4) % 5;
    if (key == hal::Key::Down) row_ = (row_ + 1) % 5;
    const int columns = row_ == 4 ? 5 : 10;
    if (column_ >= columns) column_ = columns - 1;
    if (key == hal::Key::Left) column_ = (column_ + columns - 1) % columns;
    if (key == hal::Key::Right) column_ = (column_ + 1) % columns;
    if (key != hal::Key::A) return Result::Editing;
    if (row_ < 4) append(keys()[row_ * 10 + column_]);
    else if (column_ == 0) page_ = (page_ + 1) % 3;
    else if (column_ == 1) append(' ');
    else if (column_ == 2 && length_) text_[--length_] = '\0';
    else if (column_ == 3) return Result::Accepted;
    else if (column_ == 4) return Result::Cancelled;
    return Result::Editing;
  }
  const char *text() const { return text_; }
  size_t length() const { return length_; }
  size_t limit() const { return limit_; }
  int row() const { return row_; }
  int column() const { return column_; }
  int page() const { return page_; }
  const char *keys() const {
    static const char *pages[] = {
      "abcdefghijklmnopqrstuvwxyz0123456789-._/",
      "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/",
      "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~0123456789"
    };
    return pages[page_];
  }
private:
  void append(char c) { if (length_ < limit_) { text_[length_++] = c; text_[length_] = '\0'; } }
  char text_[129] = {};
  size_t length_ = 0, limit_ = 128;
  int row_ = 0, column_ = 0, page_ = 0;
};
}
