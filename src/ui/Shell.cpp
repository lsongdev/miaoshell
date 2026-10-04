#include "Shell.h"
#include <OledMenu.h>
#include "../hal/Wifi.h"
#include "../hal/Screen.h"
#include "../hal/Buttons.h"
#include "../hal/Battery.h"
#include "../hal/Clock.h"
#include "Keyboard.h"
#include "BackButton.h"
#include <BoardConfig.h>
#include <cstring>
#include "../apps/App.h"

namespace {
constexpr uint16_t background = 0x0841, foreground = 0xFFFF;
constexpr uint16_t headerBackground = 0x1926, menuBackground = 0x10C3;
constexpr uint16_t muted = 0x8C92, accent = 0x7E37, inactive = 0x426B;
GFXcanvas1 content(board::width, board::height - board::statusHeight);
constexpr int menuInset = 6;
GFXcanvas1 menuCanvas(board::width - menuInset * 2,
                      board::height - board::statusHeight - menuInset * 2);
GFXcanvas16 status(board::width, board::statusHeight);
constexpr int rowBytes = (board::width + 7) / 8;
uint8_t previousContent[rowBytes * (board::height - board::statusHeight)];
uint16_t previousStatus[board::width * board::statusHeight];
bool firstContent = true, firstStatus = true;
bool previousHome = true;
const App *registry[] = {&apps::wifi, &apps::light, &apps::thermometer,
                         &apps::sound, &apps::buttons, &apps::mqtt, &apps::system, &apps::about};
constexpr size_t appCount = sizeof(registry) / sizeof(registry[0]);
oledmenu::Item items[appCount];
oledmenu::Menu menu;
const App *active = nullptr;
uint32_t lastFrame = 0, lastStatus = 0;
int battery = -1;
ui::BackButton backButton;

// Convert the mono canvas one row at a time, then stream a changed band
// using one address window. drawBitmap() would set a window per pixel.
void flushContent() {
  const auto *pixels = content.getBuffer();
  const bool isHome = active == nullptr;
  const bool paletteChanged = isHome != previousHome;
  int first = content.height(), last = -1;
  for (int y = 0; y < content.height(); ++y) {
    if (firstContent || paletteChanged || memcmp(pixels + y * rowBytes,
                              previousContent + y * rowBytes, rowBytes) != 0) {
      if (y < first) first = y;
      last = y;
    }
  }
  if (last < first) return;
  uint16_t row[board::width];
  hal::screen::display().startWrite();
  hal::screen::display().setAddrWindow(0, board::statusHeight + first, board::width, last - first + 1);
  for (int y = first; y <= last; ++y) {
    const auto *bits = pixels + y * rowBytes;
    for (int x = 0; x < board::width; ++x) {
      const bool inMenu = isHome && x >= menuInset && x < board::width - menuInset &&
                          y >= menuInset && y < content.height() - menuInset;
      row[x] = (bits[x / 8] & (0x80 >> (x % 8))) ? foreground :
               inMenu ? menuBackground : background;
    }
    hal::screen::display().writePixels(row, board::width);
  }
  hal::screen::display().endWrite();
  memcpy(previousContent + first * rowBytes, pixels + first * rowBytes,
         (last - first + 1) * rowBytes);
  firstContent = false;
  previousHome = isHome;
}

void open(oledmenu::Menu &m) {
  active = registry[m.selected()];
  if (active->enter) active->enter();
}
void home() {
  if (keyboard::active()) keyboard::input(hal::Key::B);
  if (active && active->leave) active->leave();
  active = nullptr;
}
void drawStatus() {
  status.fillScreen(headerBackground);
  status.setTextWrap(false);
  status.setTextColor(foreground);
  status.fillRoundRect(5, 5, 3, 6, 1, accent);
  status.setCursor(13, 5);
  String title = active ? active->title : "MiaoShell";
  if (title.length() > 9) title = title.substring(0, 6) + "...";
  status.print(title);
  char time[6];
  status.setTextColor(hal::clock::format(time) ? foreground : muted);
  status.setCursor(70, 5);
  status.print(time);
  const bool connected = hal::wifi::connected();
  const int bars = connected ? (hal::wifi::rssi() > -55 ? 3 : hal::wifi::rssi() > -75 ? 2 : 1) : 0;
  const String level = battery < 0 ? String() : String(battery);
  const int batteryX = 141 - (level.length() ? level.length() * 6 + 3 : 0);
  for (int i = 0; i < 3; ++i)
    status.fillRect(batteryX - 15 + i * 4, 10 - i * 2, 3, 2 + i * 2,
                    i < bars ? accent : inactive);
  status.setTextColor(battery < 0 ? muted : foreground);
  if (level.length()) {
    status.setCursor(155 - level.length() * 6, 5);
    status.print(level);
  }
  status.drawRoundRect(batteryX, 4, 12, 8, 2, muted);
  status.fillRect(batteryX + 12, 6, 2, 4, muted);
  if (battery < 0) {
    status.setCursor(batteryX + 3, 4);
    status.print('?');
  } else
    status.fillRect(batteryX + 2, 6, battery * 8 / 100, 4, battery <= 20 ? 0xFBA8 : accent);
  if (firstStatus || memcmp(previousStatus, status.getBuffer(), sizeof(previousStatus)) != 0) {
    hal::screen::display().drawRGBBitmap(0, 0, status.getBuffer(), board::width, board::statusHeight);
    memcpy(previousStatus, status.getBuffer(), sizeof(previousStatus));
    firstStatus = false;
  }
}
}
namespace shell {
void begin() {
  if (!content.getBuffer() || !status.getBuffer() || !menuCanvas.getBuffer()) {
    Serial.println("Unable to allocate UI canvases");
    return;
  }
  for (size_t i = 0; i < appCount; ++i) items[i] = oledmenu::Item(registry[i]->title, open);
  menu.setItems(items, appCount);
  menu.style().itemHeight = 24;
  menu.style().padding = 8;
  menu.style().animation = 0;
  content.setTextWrap(false);
}
void loop() {
  const uint32_t now = millis();
  const auto key = hal::buttons::poll(now);
  const bool backPressed = hal::buttons::pressed(hal::Key::B);
  const auto back = backButton.update(backPressed, now);
  // Handle Back before overlays or app callbacks. Every app can return home,
  // including apps with no input handler; a long press fires before release.
  if (active && back == ui::BackButton::Event::LongPress) {
    if (keyboard::active() || !active->longBack || !active->longBack()) home();
  } else if (active && back == ui::BackButton::Event::ShortPress) {
    if (keyboard::active()) keyboard::input(hal::Key::B);
    else if (!active->input || !active->input(hal::Key::B)) home();
  } else if (backPressed || key == hal::Key::B) {
    // Wait for short/long classification and consume the entire B gesture.
  } else if (keyboard::active()) {
    if (key != hal::Key::None) keyboard::input(key);
  } else if (active) {
    if (key != hal::Key::None && active->input) active->input(key);
  } else {
    if (key == hal::Key::Up) menu.previous();
    if (key == hal::Key::Down) menu.next();
    if (key == hal::Key::A || key == hal::Key::Right) menu.activate();
  }
  if (active && active->update) active->update(now);
  if (!content.getBuffer() || !status.getBuffer() || !menuCanvas.getBuffer()) return;
  if (key == hal::Key::None && back == ui::BackButton::Event::None && now - lastFrame < 33) return;
  lastFrame = now;
  if (now - lastStatus >= 1000) { lastStatus = now; battery = hal::battery::percent(); }
  content.fillScreen(0);
  content.setTextSize(1);
  content.setTextColor(1);
  if (keyboard::active()) keyboard::draw(content);
  else if (active) active->draw(content);
  else {
    menuCanvas.fillScreen(0);
    menu.draw(menuCanvas);
    content.drawBitmap(menuInset, menuInset, menuCanvas.getBuffer(),
                       menuCanvas.width(), menuCanvas.height(), 1);
  }
  flushContent();
  drawStatus();
}
}
