#include "App.h"
#include "../hal/Buzzer.h"
#include "../ui/Page.h"
namespace {
int frequency = 1000;
uint32_t until = 0;
bool playing = false;
void leave() { hal::buzzer::stop(); playing = false; }
bool input(hal::Key key) {
  if (key == hal::Key::Right) frequency = min(4000, frequency + 100);
  if (key == hal::Key::Left) frequency = max(100, frequency - 100);
  if (key == hal::Key::A) {
    hal::buzzer::play(frequency); until = millis() + 200; playing = true;
  }
  return key != hal::Key::B;
}
void update(uint32_t now) {
  if (playing && static_cast<int32_t>(now - until) >= 0) leave();
}
void draw(Adafruit_GFX &g) {
  page::line(g, 0, playing ? "Buzzer playing" : "Buzzer frequency");

  g.setTextSize(2);
  String value = String(frequency) + " Hz";
  int16_t x1, y1;
  uint16_t textWidth, textHeight;
  g.getTextBounds(value, 0, 0, &x1, &y1, &textWidth, &textHeight);
  g.setCursor((g.width() - textWidth) / 2, 28);
  g.print(value);
  g.setTextSize(1);

  const int16_t trackX = 10;
  const int16_t trackY = 62;
  const int16_t trackWidth = g.width() - 20;
  const int16_t innerWidth = trackWidth - 4;
  const int16_t fillWidth = (frequency - 100) * innerWidth / 3900;
  g.drawRoundRect(trackX, trackY, trackWidth, 10, 3, 1);
  if (fillWidth > 0) g.fillRoundRect(trackX + 2, trackY + 2, fillWidth, 6, 2, 1);
  g.fillCircle(trackX + 2 + fillWidth, trackY + 5, 3, 1);

  g.setCursor(trackX, 78);
  g.print("100 Hz");
  g.setCursor(g.width() - 39, 78);
  g.print("4 kHz");
  page::hint(g, "LEFT/RIGHT: tune   A: play");
}
}
const App apps::sound = {"Sound", nullptr, leave, input, nullptr, update, draw};
