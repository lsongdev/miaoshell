#include "Keyboard.h"
namespace keyboard {
namespace {
ui::KeyboardState state;
Request request;
bool visible = false;
}
void open(const Request &r) { request = r; state.begin(r.initial, r.maxLength); visible = true; }
bool active() { return visible; }
void input(hal::Key key) {
  const auto result = state.input(key);
  if (result == ui::KeyboardState::Result::Editing) return;
  // Complete after closing, so a callback can open the next input field.
  visible = false;
  if (request.complete) request.complete(result == ui::KeyboardState::Result::Accepted, state.text());
}
void draw(Adafruit_GFX &g) {
  g.setCursor(4, 2); g.print(request.title);
  String value = state.text();
  g.setCursor(4, 16);
  if (value.length() > 24) { g.print('<'); value = value.substring(value.length() - 23); }
  g.print(value); g.print('_');
  g.drawFastHLine(4, 28, g.width() - 8, 1);
  for (int row = 0; row < 4; ++row) {
    for (int col = 0; col < 10; ++col) {
      const int x = col * 16, y = 32 + row * 14;
      if (state.row() == row && state.column() == col) g.drawRoundRect(x, y, 15, 13, 2, 1);
      g.setCursor(x + 5, y + 3); g.print(state.keys()[row * 10 + col]);
    }
  }
  const char *controls[] = {state.page() == 0 ? "abc" : state.page() == 1 ? "ABC" : "123", "SP", "DEL", "OK", "BACK"};
  for (int col = 0; col < 5; ++col) {
    const int x = col * 32;
    if (state.row() == 4 && state.column() == col) g.drawRoundRect(x, 92, 31, 18, 3, 1);
    g.setCursor(x + (32 - strlen(controls[col]) * 6) / 2, 98); g.print(controls[col]);
  }
}
}
