#include "simulationmqtt.h"
#include "logger.h"

#include <utility>

extern st_mqttClient mqtt;

SimulationMqtt::SimulationMqtt(Dispatcher dispatcher) :
    dispatch(std::move(dispatcher)), active(std::make_shared<std::atomic<bool>>(false)) {}

SimulationMqtt::~SimulationMqtt()
{
  stop();
}

bool SimulationMqtt::start()
{
  if (initialized)
    return threaded;

  int rc = mosquitto_lib_init();
  if (rc != MOSQ_ERR_SUCCESS) {
    _error("unable to initialize MQTT: %s", mosquitto_strerror(rc));
    return false;
  }
  initialized = true;
  active = std::make_shared<std::atomic<bool>>(true);

  if (!createMqttClient()) {
    stop();
    return false;
  }

  mqtt.connected = false;
  mosquitto_user_data_set(mqtt.client, this);
  mosquitto_connect_callback_set(mqtt.client, onConnect);
  mosquitto_disconnect_callback_set(mqtt.client, onDisconnect);
  mosquitto_message_callback_set(mqtt.client, onMessage);

  rc = mosquitto_reconnect_delay_set(mqtt.client, MQTT_CONNECT_WAIT,
      MQTT_CONNECT_WAIT_MAX, true);
  if (rc == MOSQ_ERR_SUCCESS)
    rc = mosquitto_connect_async(mqtt.client, mqtt.server, mqtt.port, mqtt.keepalive);
  if (rc != MOSQ_ERR_SUCCESS && rc != MOSQ_ERR_ERRNO) {
    _error("unable to configure asynchronous MQTT: %s", mosquitto_strerror(rc));
    stop();
    return false;
  }

  rc = mosquitto_loop_start(mqtt.client);
  if (rc != MOSQ_ERR_SUCCESS) {
    _error("unable to start MQTT network loop: %s", mosquitto_strerror(rc));
    stop();
    return false;
  }
  threaded = true;
  return true;
}

void SimulationMqtt::stop()
{
  active->store(false);
  if (!initialized)
    return;

  if (mqtt.client != nullptr) {
    mosquitto_disconnect(mqtt.client);
    if (threaded)
      mosquitto_loop_stop(mqtt.client, true);
    mosquitto_destroy(mqtt.client);
    mqtt.client = nullptr;
  }
  threaded = false;
  mqtt.connected = false;
  mosquitto_lib_cleanup();
  initialized = false;
}

void SimulationMqtt::post(Callback callback)
{
  auto guard = active;
  if (!guard->load())
    return;

  dispatch([guard, callback = std::move(callback)] {
    if (guard->load())
      callback();
  });
}

void SimulationMqtt::onConnect(struct mosquitto *, void *owner, int rc)
{
  auto *self = static_cast<SimulationMqtt *>(owner);
  self->post([rc] {
    if (rc != 0) {
      mqtt.connected = false;
      _error("MQTT connection refused: %s", mosquitto_connack_string(rc));
      return;
    }
    mqttOnConnect(mqtt.client, nullptr, rc);
  });
}

void SimulationMqtt::onDisconnect(struct mosquitto *, void *owner, int rc)
{
  auto *self = static_cast<SimulationMqtt *>(owner);
  self->post([rc] {
    mqtt.connected = false;
    if (rc != 0)
      _error("MQTT disconnected: %s; reconnecting in background", mosquitto_strerror(rc));
  });
}

void SimulationMqtt::onMessage(struct mosquitto *, void *owner,
    const struct mosquitto_message *message)
{
  auto *self = static_cast<SimulationMqtt *>(owner);
  if (message == nullptr || message->topic == nullptr || message->payloadlen < 0 ||
      message->payloadlen > MQTT_MAX_PAYLOAD_LEN ||
      (message->payloadlen > 0 && message->payload == nullptr)) {
    self->post([] { _error("ignoring invalid or oversized MQTT message"); });
    return;
  }

  auto copy = std::shared_ptr<mosquitto_message>(new mosquitto_message{},
      [](mosquitto_message *value) {
        mosquitto_message_free_contents(value);
        delete value;
      });
  if (mosquitto_message_copy(copy.get(), message) != MOSQ_ERR_SUCCESS) {
    self->post([] { _error("unable to queue MQTT message"); });
    return;
  }
  self->post([copy] { mqttOnMessage(mqtt.client, nullptr, copy.get()); });
}