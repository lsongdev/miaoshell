#include <Arduino.h>
#include "hal/Screen.h"
#include "hal/Buttons.h"
#include "hal/Battery.h"
#include "hal/Buzzer.h"
#include "hal/Light.h"
#include "hal/Thermistor.h"
#include "hal/Wifi.h"
#include "services/MqttClient.h"
#include "ui/Shell.h"

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  hal::screen::begin();
  hal::buttons::begin();
  hal::battery::begin();
  hal::buzzer::begin();
  hal::light::begin();
  hal::thermistor::begin();
  hal::wifi::begin();
  const bool mqttReady = mqtt::begin();
  shell::begin();
  Serial.printf("XiaoMiao ready; heap=%u; MQTT=%s\n", ESP.getFreeHeap(), mqttReady ? "ready" : "unavailable");
}
void loop() {
  hal::wifi::update(millis());
  shell::loop();
  delay(1);
}
