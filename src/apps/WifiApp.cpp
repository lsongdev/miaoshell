#include "App.h"
#include "../hal/Wifi.h"
#include "../ui/Keyboard.h"
#include "../ui/Icons.h"
#include "../ui/Page.h"
namespace {
namespace wifi = hal::wifi;
size_t selected = 0;
String chosenSsid, message;
uint32_t messageExpires = 0;
void notify(const char *text) { message = text; messageExpires = millis() + 2500; }
void configure(const String &name, const String &password) {
  switch (wifi::configure(name, password)) {
    case wifi::ConfigureResult::Started: notify("Saved; connecting..."); break;
    case wifi::ConfigureResult::Busy: notify("Wait for scan to finish"); break;
    case wifi::ConfigureResult::Invalid: notify("Invalid Wi-Fi settings"); break;
    case wifi::ConfigureResult::SaveFailed: notify("Unable to save Wi-Fi"); break;
  }
}
void passwordEntered(bool accepted, const char *value) {
  if (!accepted) return;
  if (strlen(value) < 8) { notify("Password needs 8+ chars"); return; }
  configure(chosenSsid, value);
}
void join() {
  const auto &ap = wifi::network(selected);
  if (wifi::connected() && wifi::ssid() == ap.ssid) { notify("Already connected"); return; }
  if (!ap.personal) { notify("Auth type unsupported"); return; }
  if (wifi::scanning()) { notify("Wait for scan to finish"); return; }
  chosenSsid = ap.ssid;
  if (ap.secured) keyboard::open({"Wi-Fi password", "", 63, passwordEntered});
  else configure(chosenSsid, "");
}
void enter() { message = ""; wifi::scan(); }
bool input(hal::Key key) {
  if (selected >= wifi::count()) selected = 0;
  if (key == hal::Key::B) return false;
  if (key == hal::Key::Left) { message = ""; wifi::scan(); selected = 0; }
  if (wifi::count()) {
    if (key == hal::Key::Up) selected = selected ? selected - 1 : wifi::count() - 1;
    if (key == hal::Key::Down) selected = (selected + 1) % wifi::count();
    if (key == hal::Key::A || key == hal::Key::Right) join();
  }
  return true;
}
void update(uint32_t) { if (selected >= wifi::count()) selected = 0; }
void draw(Adafruit_GFX &g) {
  String status;
  if (message.length() && static_cast<int32_t>(messageExpires - millis()) > 0) status = message;
  else if (wifi::scanning()) status = "Scanning...";
  else if (wifi::state() == wifi::State::Connecting) status = "Connecting...";
  else if (wifi::connected()) status = "Connected: " + wifi::ssid().substring(0, 13);
  else if (wifi::state() == wifi::State::Failed) status = "Offline; will retry";
  else if (wifi::scanFailed()) status = "Scan failed";
  else status = "Choose a network";
  g.setCursor(6, 4); g.print(status.substring(0, 24));
  g.setCursor(6, 17); g.print(("Saved: " + wifi::configuredSsid()).substring(0, 24));
  const size_t first = selected >= 3 ? selected - 2 : 0;
  for (size_t i = first; i < wifi::count() && i < first + 3; ++i) {
    const auto &ap = wifi::network(i);
    const int y = 32 + (i - first) * 20;
    if (i == selected) g.drawRoundRect(3, y, 154, 18, 3, 1);
    icons::signal(g, 8, y + 4, ap.rssi);
    g.setCursor(24, y + 5); g.print(ap.ssid.substring(0, 19));
    if (ap.secured) icons::lock(g, 144, y + 3);
  }
  if (!wifi::count() && !wifi::scanning()) page::line(g, 3, "LEFT: scan again");
  page::hint(g, "A:join LEFT:scan B:back");
}
}
const App apps::wifi = {"Wi-Fi setup", enter, nullptr, input, nullptr, update, draw};
