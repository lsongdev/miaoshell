#pragma once
#include <stdint.h>
#include <string.h>
namespace mqtt {
struct Config {
  char host[65] = "broker.emqx.io";
  uint16_t port = 1883;
  char username[65] = {};
  char password[65] = {};
  char topic[97] = {};
};
inline bool validHost(const char *host) {
  if (!host[0]) return false;
  for (const char *p = host; *p; ++p)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
          (*p >= '0' && *p <= '9') || *p == '.' || *p == '-')) return false;
  return true;
}
inline bool validTopic(const char *topic, bool filter) {
  if (!topic[0]) return false;
  for (size_t i = 0; topic[i]; ++i) {
    if (topic[i] == '#') {
      if (!filter || (i && topic[i - 1] != '/') || topic[i + 1]) return false;
    }
    if (topic[i] == '+') {
      if (!filter || (i && topic[i - 1] != '/') || (topic[i + 1] && topic[i + 1] != '/')) return false;
    }
  }
  return true;
}
inline bool validConfig(const Config &config) {
  return validHost(config.host) && config.port && (!config.topic[0] || validTopic(config.topic, true));
}
// MQTT may deliver a large message as multiple chunks. Keep a bounded preview
// and expose it only after the complete message has arrived.
class MessageAssembler {
public:
  bool append(const char *topic, size_t topicLength, const char *data, size_t length,
              size_t offset, size_t total) {
    if (!offset) {
      received_ = 0; total_ = total; valid_ = true;
      const size_t n = topicLength < 96 ? topicLength : 96;
      memcpy(topic_, topic, n); topic_[n] = 0;
      payload_[0] = 0; truncated_ = total > 128 || topicLength > 96;
    }
    if (!valid_ || offset != received_ || total != total_ || length > total - received_) {
      valid_ = false; return false;
    }
    if (offset < 128) {
      const size_t n = length < 128 - offset ? length : 128 - offset;
      memcpy(payload_ + offset, data, n); payload_[offset + n] = 0;
    }
    received_ += length;
    return received_ == total_;
  }
  const char *topic() const { return topic_; }
  const char *payload() const { return payload_; }
  bool truncated() const { return truncated_; }
private:
  char topic_[97] = {}, payload_[129] = {};
  size_t received_ = 0, total_ = 0;
  bool valid_ = false, truncated_ = false;
};
}
