#include "App.h"
#include "../hal/Buzzer.h"
#include "../ui/Page.h"
namespace {
int frequency = 1000;
uint32_t until = 0;
bool playing = false;
void leave() { hal::buzzer::stop(); playing = false; }
bool input(hal::Key key) {
  if (key == hal::Key::Up) frequency = min(4000, frequency + 100);
  if (key == hal::Key::Down) frequency = max(100, frequency - 100);
  if (key == hal::Key::A) {
    hal::buzzer::play(frequency); until = millis() + 200; playing = true;
  }
  return key != hal::Key::B;
}
void update(uint32_t now) {
  if (playing && static_cast<int32_t>(now - until) >= 0) leave();
}
void draw(Adafruit_GFX &g) {
  page::line(g, 0, "Buzzer: " + String(frequency) + " Hz");
  page::line(g, 2, "UP/DOWN: frequency");
  page::line(g, 4, playing ? "Playing" : "A: play 200 ms");
  page::hint(g, "B: back");
}
}
const App apps::sound = {"Sound", nullptr, leave, input, nullptr, update, draw};
