#ifndef SIMULATIONMQTT_H
#define SIMULATIONMQTT_H

#include "mqtt.h"

#include <atomic>
#include <functional>
#include <memory>

class SimulationMqtt
{
public:
  using Callback = std::function<void()>;
  using Dispatcher = std::function<void(Callback)>;

  explicit SimulationMqtt(Dispatcher dispatcher);
  ~SimulationMqtt();
  SimulationMqtt(const SimulationMqtt&) = delete;
  SimulationMqtt& operator=(const SimulationMqtt&) = delete;

  bool start();
  void stop();

private:
  Dispatcher dispatch;
  std::shared_ptr<std::atomic<bool>> active;
  bool initialized = false;
  bool threaded = false;

  void post(Callback callback);
  static void onConnect(struct mosquitto *, void *, int);
  static void onDisconnect(struct mosquitto *, void *, int);
  static void onMessage(struct mosquitto *, void *, const struct mosquitto_message *);
};

#endif