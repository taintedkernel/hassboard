#include "simulationmqtt.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

extern st_mqttClient mqtt;
volatile bool girderRunning = true;
char mqtt_username[] = "";
char mqtt_password[] = "";

using ConnectionCallback = void (*)(struct mosquitto *, void *, int);
using MessageCallback = void (*)(struct mosquitto *, void *, const struct mosquitto_message *);
ConnectionCallback connectedCallback;
ConnectionCallback disconnectedCallback;
MessageCallback messageCallback;
void *callbackOwner;
int connectResult = MOSQ_ERR_SUCCESS;
int loopResult = MOSQ_ERR_SUCCESS;
unsigned connectCalls = 0;
unsigned loopCalls = 0;
unsigned stopCalls = 0;
const auto guiThread = std::this_thread::get_id();
std::vector<std::string> subscriptions;
std::vector<std::pair<std::string, std::string>> messages;

void _debug(const char *, ...) {}
void _log(const char *, ...) {}
void _error(const char *, ...) {}

void mqttOnMessage(struct mosquitto *, void *, const struct mosquitto_message *message)
{
  assert(std::this_thread::get_id() == guiThread);
  messages.emplace_back(message->topic,
      std::string(static_cast<const char *>(message->payload), message->payloadlen));
}

extern "C" void mosquitto_user_data_set(struct mosquitto *, void *owner)
{
  callbackOwner = owner;
}

extern "C" void mosquitto_connect_callback_set(struct mosquitto *, ConnectionCallback callback)
{
  connectedCallback = callback;
}

extern "C" void mosquitto_disconnect_callback_set(struct mosquitto *, ConnectionCallback callback)
{
  disconnectedCallback = callback;
}

extern "C" void mosquitto_message_callback_set(struct mosquitto *, MessageCallback callback)
{
  messageCallback = callback;
}

extern "C" int mosquitto_reconnect_delay_set(struct mosquitto *, unsigned delay,
    unsigned maximum, bool exponential)
{
  assert(delay == MQTT_CONNECT_WAIT);
  assert(maximum == MQTT_CONNECT_WAIT_MAX);
  assert(exponential);
  return MOSQ_ERR_SUCCESS;
}

extern "C" int mosquitto_connect_async(struct mosquitto *, const char *host,
    int port, int keepalive)
{
  assert(std::this_thread::get_id() == guiThread);
  assert(std::string(host) == MQTT_HOST);
  assert(port == 1883 && keepalive == 60);
  ++connectCalls;
  return connectResult;
}

extern "C" int mosquitto_loop_start(struct mosquitto *)
{
  ++loopCalls;
  return loopResult;
}

extern "C" int mosquitto_loop_stop(struct mosquitto *, bool force)
{
  assert(force);
  ++stopCalls;
  return MOSQ_ERR_SUCCESS;
}

extern "C" int mosquitto_disconnect(struct mosquitto *client)
{
  disconnectedCallback(client, callbackOwner, 0);
  return MOSQ_ERR_SUCCESS;
}

extern "C" int mosquitto_subscribe(struct mosquitto *, int *, const char *topic, int)
{
  assert(std::this_thread::get_id() == guiThread);
  subscriptions.emplace_back(topic);
  return MOSQ_ERR_SUCCESS;
}

extern "C" int mosquitto_connect(struct mosquitto *, const char *, int, int)
{
  std::abort();
}

extern "C" int mosquitto_reconnect(struct mosquitto *)
{
  std::abort();
}

void drain(std::vector<SimulationMqtt::Callback>& pending)
{
  auto callbacks = std::exchange(pending, {});
  for (auto& callback : callbacks)
    callback();
}

void testQueuedCallbacks()
{
  std::vector<SimulationMqtt::Callback> pending;
  const auto previousSubscriptions = subscriptions.size();
  const auto previousMessages = messages.size();
  {
    SimulationMqtt loop([&pending](auto callback) { pending.push_back(std::move(callback)); });
    assert(loop.start());
    assert(!mqtt.connected);
    const auto previousConnectCalls = connectCalls;
    assert(loop.start());
    assert(connectCalls == previousConnectCalls);

    char topic[] = CALENDAR_EVENT;
    char payload[] = {'4', '2'};
    mosquitto_message message{};
    message.topic = topic;
    message.payload = payload;
    message.payloadlen = sizeof(payload);
    std::thread network([&] {
      connectedCallback(mqtt.client, callbackOwner, 0);
      messageCallback(mqtt.client, callbackOwner, &message);
      disconnectedCallback(mqtt.client, callbackOwner, MOSQ_ERR_CONN_LOST);
    });
    network.join();
    assert(!mqtt.connected);
    assert(subscriptions.size() == previousSubscriptions);
    assert(messages.size() == previousMessages);

    std::fill(std::begin(topic), std::end(topic) - 1, 'x');
    payload[0] = '9';
    drain(pending);
    assert(!mqtt.connected);
    assert(subscriptions.size() > previousSubscriptions);
    assert(messages.back().first == CALENDAR_EVENT);
    assert(messages.back().second == "42");

    const auto firstSubscriptionCount = subscriptions.size() - previousSubscriptions;
    std::thread reconnect([&] { connectedCallback(mqtt.client, callbackOwner, 0); });
    reconnect.join();
    assert(!mqtt.connected);
    drain(pending);
    assert(mqtt.connected);
    assert(subscriptions.size() == previousSubscriptions + 2 * firstSubscriptionCount);

    std::thread refused([&] { connectedCallback(mqtt.client, callbackOwner, 5); });
    refused.join();
    drain(pending);
    assert(!mqtt.connected && girderRunning);

    message.payloadlen = MQTT_MAX_PAYLOAD_LEN + 1;
    const auto deliveredMessages = messages.size();
    std::thread oversized([&] { messageCallback(mqtt.client, callbackOwner, &message); });
    oversized.join();
    drain(pending);
    assert(messages.size() == deliveredMessages);

    std::thread late([&] { connectedCallback(mqtt.client, callbackOwner, 0); });
    late.join();
    assert(!pending.empty());
  }
  assert(mqtt.client == nullptr && !mqtt.connected);
  const auto subscribedBeforeDrain = subscriptions.size();
  drain(pending);
  assert(subscriptions.size() == subscribedBeforeDrain);
}

void testFailureAndRestart()
{
  std::vector<SimulationMqtt::Callback> pending;
  SimulationMqtt loop([&pending](auto callback) { pending.push_back(std::move(callback)); });
  connectResult = MOSQ_ERR_ERRNO;
  assert(loop.start());
  const auto previousStops = stopCalls;
  connectedCallback(mqtt.client, callbackOwner, 0);
  loop.stop();
  assert(stopCalls == previousStops + 1);
  loop.stop();
  assert(stopCalls == previousStops + 1);
  drain(pending);
  assert(!mqtt.connected && mqtt.client == nullptr);

  connectResult = MOSQ_ERR_INVAL;
  assert(!loop.start());
  assert(mqtt.client == nullptr);

  connectResult = MOSQ_ERR_SUCCESS;
  loopResult = MOSQ_ERR_NOT_SUPPORTED;
  assert(!loop.start());
  assert(mqtt.client == nullptr);

  loopResult = MOSQ_ERR_SUCCESS;
  assert(loop.start());
  connectedCallback(mqtt.client, callbackOwner, 0);
  drain(pending);
  assert(mqtt.connected);
  loop.stop();
  assert(mqtt.client == nullptr && !mqtt.connected);
}

int main()
{
  testQueuedCallbacks();
  testFailureAndRestart();
  assert(connectCalls > 0 && loopCalls > 0 && stopCalls > 0);
  std::cout << "Simulator MQTT checks passed: async startup, GUI dispatch, owned messages, resubscription, and shutdown.\n";
}