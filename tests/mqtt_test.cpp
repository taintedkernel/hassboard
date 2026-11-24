#include "mqtt.h"

#include <array>
#include <cassert>
#include <iostream>
#include <limits>
#include <string>

volatile bool girderRunning = false;
char mqtt_username[] = "";
char mqtt_password[] = "";

void mqttOnMessage(struct mosquitto *, void *, const struct mosquitto_message *) {}
void _debug(const char *, ...) {}
void _log(const char *, ...) {}
void _error(const char *, ...) {}

void testLengthBoundedPayload()
{
  char topic[] = DEBUG_WIDGET;
  std::array<char, 2> raw{'4', '2'};
  mosquitto_message message{};
  message.topic = topic;
  message.payload = raw.data();
  message.payloadlen = raw.size();
  std::string decoded;
  assert(decodeMqttPayload(&message, decoded));
  assert(decoded == "42");
  assert(decoded.c_str()[decoded.size()] == '\0');

  std::array<char, 3> trailing{'7', '5', 'x'};
  message.payload = trailing.data();
  message.payloadlen = 2;
  assert(decodeMqttPayload(&message, decoded));
  assert(decoded == "75");
  uint8_t brightness = 0;
  assert(parseMqttBrightness(decoded, brightness));
  assert(brightness == 75);

  std::string maximum(MQTT_MAX_PAYLOAD_LEN, 'a');
  message.payload = maximum.data();
  message.payloadlen = maximum.size();
  assert(decodeMqttPayload(&message, decoded));
  assert(decoded == maximum);

  message.payload = raw.data();
  message.payloadlen = MQTT_MAX_PAYLOAD_LEN + 1;
  assert(!decodeMqttPayload(&message, decoded));
  message.payloadlen = std::numeric_limits<int>::max();
  assert(!decodeMqttPayload(&message, decoded));

  message.payloadlen = -1;
  assert(!decodeMqttPayload(&message, decoded));
  message.payloadlen = 1;
  message.payload = nullptr;
  assert(!decodeMqttPayload(&message, decoded));
  message.topic = nullptr;
  assert(!decodeMqttPayload(&message, decoded));
  assert(!decodeMqttPayload(nullptr, decoded));

  std::array<char, 3> binary{'a', '\0', 'b'};
  message.topic = topic;
  message.payload = binary.data();
  message.payloadlen = binary.size();
  assert(!decodeMqttPayload(&message, decoded));

  std::string multiline = "first line\nsecond line";
  message.payload = multiline.data();
  message.payloadlen = multiline.size();
  assert(decodeMqttPayload(&message, decoded));
  assert(decoded == multiline);
}

void testEmptyPayloads()
{
  mosquitto_message message{};
  std::string decoded = "previous value";
  char alert[] = WEATHER_ALERT;
  message.topic = alert;
  assert(decodeMqttPayload(&message, decoded));
  assert(decoded.empty());

  char calendar[] = CALENDAR_EVENT;
  message.topic = calendar;
  assert(decodeMqttPayload(&message, decoded));
  assert(decoded.empty());

  char brightness[] = SIGN_BRIGHTNESS;
  message.topic = brightness;
  assert(!decodeMqttPayload(&message, decoded));
  char temperature[] = HASS_OUT_TEMP;
  message.topic = temperature;
  assert(!decodeMqttPayload(&message, decoded));
}

void testBrightnessValidation()
{
  for (int expected = 0; expected <= 100; ++expected) {
    uint8_t brightness = 255;
    assert(parseMqttBrightness(std::to_string(expected), brightness));
    assert(brightness == expected);
  }

  const std::string invalid[] = {
    "", " ", " 10", "10 ", "+10", "-1", "101", "256", "10.5", "50junk",
    "999999999999999999999999999999999999", "nan", "0x10",
    std::string("50\0x", 4)
  };
  for (const auto& payload : invalid) {
    uint8_t brightness = 42;
    assert(!parseMqttBrightness(payload, brightness));
    assert(brightness == 42);
  }
}

int main()
{
  testLengthBoundedPayload();
  testEmptyPayloads();
  testBrightnessValidation();
  std::cout << "MQTT checks passed: bounded text payloads, clear messages, and brightness validation.\n";
}