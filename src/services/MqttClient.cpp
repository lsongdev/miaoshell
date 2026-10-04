#include "MqttClient.h"
#include <Arduino.h>
#include <mqtt_client.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <stdio.h>
namespace mqtt {
namespace {
enum class Operation { Connect, Disconnect, Subscribe, Publish };
struct Command { Operation operation; Config config; char payload[129]; };
QueueHandle_t commands = nullptr;
portMUX_TYPE mutex = portMUX_INITIALIZER_UNLOCKED;
Snapshot current;
char subscribedTopic[97] = {};
MessageAssembler incoming;

void setState(State state, const char *note) {
  portENTER_CRITICAL(&mutex);
  current.state = state;
  strlcpy(current.note, note, sizeof(current.note));
  portEXIT_CRITICAL(&mutex);
}
void note(const char *text) {
  portENTER_CRITICAL(&mutex);
  strlcpy(current.note, text, sizeof(current.note));
  portEXIT_CRITICAL(&mutex);
}
void event(void *, esp_event_base_t, int32_t id, void *data) {
  const auto e = static_cast<esp_mqtt_event_handle_t>(data);
  switch (id) {
    case MQTT_EVENT_BEFORE_CONNECT: setState(State::Connecting, "Connecting..."); break;
    case MQTT_EVENT_CONNECTED: {
      setState(State::Connected, "Connected");
      char topic[97];
      portENTER_CRITICAL(&mutex);
      strlcpy(topic, subscribedTopic, sizeof(topic));
      portEXIT_CRITICAL(&mutex);
      if (topic[0] && esp_mqtt_client_subscribe(e->client, topic, 1) < 0) note("Subscribe failed");
      break;
    }
    case MQTT_EVENT_DISCONNECTED:
      if (snapshot().state != State::Error) setState(State::Disconnected, "Disconnected / retrying");
      break;
    case MQTT_EVENT_SUBSCRIBED: note("Subscribed"); break;
    case MQTT_EVENT_PUBLISHED:
      portENTER_CRITICAL(&mutex);
      ++current.published;
      portEXIT_CRITICAL(&mutex);
      note("Publish acknowledged");
      break;
    case MQTT_EVENT_ERROR:
      setState(State::Error, e->error_handle && e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED
               ? "Broker rejected connection" : "Network error / retrying");
      break;
    case MQTT_EVENT_DATA:
      if (incoming.append(e->topic ? e->topic : "", e->topic_len, e->data ? e->data : "",
                          e->data_len, e->current_data_offset, e->total_data_len)) {
        portENTER_CRITICAL(&mutex);
        strlcpy(current.topic, incoming.topic(), sizeof(current.topic));
        strlcpy(current.payload, incoming.payload(), sizeof(current.payload));
        current.truncated = incoming.truncated();
        ++current.received;
        portEXIT_CRITICAL(&mutex);
      }
      break;
    default: break;
  }
}
void worker(void *) {
  esp_mqtt_client_handle_t client = nullptr;
  Command command;
  for (;;) {
    if (xQueueReceive(commands, &command, portMAX_DELAY) != pdTRUE) continue;
    if (command.operation == Operation::Connect || command.operation == Operation::Disconnect) {
      if (client) { esp_mqtt_client_stop(client); esp_mqtt_client_destroy(client); client = nullptr; }
      if (command.operation == Operation::Disconnect) { setState(State::Disconnected, "Disconnected"); continue; }
      portENTER_CRITICAL(&mutex);
      strlcpy(subscribedTopic, command.config.topic, sizeof(subscribedTopic));
      portEXIT_CRITICAL(&mutex);
      esp_mqtt_client_config_t config = {};
      config.host = command.config.host;
      config.port = command.config.port;
      config.username = command.config.username[0] ? command.config.username : nullptr;
      config.password = command.config.password[0] ? command.config.password : nullptr;
      config.transport = MQTT_TRANSPORT_OVER_TCP;
      config.protocol_ver = MQTT_PROTOCOL_V_3_1_1;
      config.keepalive = 30;
      config.network_timeout_ms = 3000;
      config.reconnect_timeout_ms = 5000;
      setState(State::Connecting, "Connecting...");
      client = esp_mqtt_client_init(&config); // SDK copies the configuration strings.
      if (!client) { setState(State::Error, "MQTT allocation failed"); continue; }
      if (esp_mqtt_client_register_event(client, static_cast<esp_mqtt_event_id_t>(ESP_EVENT_ANY_ID), event, nullptr) != ESP_OK ||
          esp_mqtt_client_start(client) != ESP_OK) {
        esp_mqtt_client_destroy(client); client = nullptr;
        setState(State::Error, "MQTT start failed");
      }
    } else if (!client || snapshot().state != State::Connected) {
      note("Connect before sending");
    } else if (command.operation == Operation::Subscribe) {
      char previous[97];
      portENTER_CRITICAL(&mutex);
      strlcpy(previous, subscribedTopic, sizeof(previous));
      strlcpy(subscribedTopic, command.config.topic, sizeof(subscribedTopic));
      portEXIT_CRITICAL(&mutex);
      if (previous[0] && strcmp(previous, command.config.topic)) esp_mqtt_client_unsubscribe(client, previous);
      if (!command.config.topic[0]) note("Subscription cleared");
      else if (esp_mqtt_client_subscribe(client, command.config.topic, 1) < 0) note("Subscribe failed");
    } else {
      if (esp_mqtt_client_get_outbox_size(client) >= 8192) note("Publish queue full");
      else if (esp_mqtt_client_enqueue(client, command.config.topic, command.payload, strlen(command.payload), 1, 0, true) < 0)
        note("Publish failed");
      else note("Publish queued");
    }
  }
}
bool send(const Command &command) { return commands && xQueueSend(commands, &command, 0) == pdTRUE; }
}
bool begin() {
  if (commands) return true;
  commands = xQueueCreate(4, sizeof(Command));
  if (!commands) return false;
  if (xTaskCreate(worker, "mqtt-control", 6144, nullptr, 1, nullptr) != pdPASS) {
    vQueueDelete(commands); commands = nullptr; return false;
  }
  return true;
}
bool connect(const Config &config) {
  if (!validConfig(config)) return false;
  Command command = {}; command.operation = Operation::Connect; command.config = config;
  if (!send(command)) return false;
  portENTER_CRITICAL(&mutex);
  current.running = true;
  portEXIT_CRITICAL(&mutex);
  return true;
}
bool disconnect() {
  Command command = {}; command.operation = Operation::Disconnect;
  if (!send(command)) return false;
  portENTER_CRITICAL(&mutex);
  current.running = false;
  portEXIT_CRITICAL(&mutex);
  return true;
}
bool subscribe(const char *topic) {
  if (strlen(topic) > 96 || (topic[0] && !validTopic(topic, true))) return false;
  Command command = {}; command.operation = Operation::Subscribe;
  strlcpy(command.config.topic, topic, sizeof(command.config.topic)); return send(command);
}
bool publish(const char *topic, const char *payload) {
  if (strlen(topic) > 96 || strlen(payload) > 128 || !validTopic(topic, false)) return false;
  Command command = {}; command.operation = Operation::Publish;
  strlcpy(command.config.topic, topic, sizeof(command.config.topic));
  strlcpy(command.payload, payload, sizeof(command.payload)); return send(command);
}
Snapshot snapshot() {
  portENTER_CRITICAL(&mutex);
  const Snapshot result = current;
  portEXIT_CRITICAL(&mutex);
  return result;
}
}
