#include "smartgirder.h"

#ifdef _SIMULATE

#include <mosquitto.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <ctime>

#include <wx/wx.h>
#include <wx/sizer.h>
#include <wx/timer.h>

#include "dashboard.h"
#include "display.h"
#include "logger.h"
#include "matrix.h"
#include "mqtt.h"
#include "widgetmanager.h"

#define SIM_UPDATE_INTERVAL_MS 5
#define SIM_RENDER_INTERVAL_MS 16

extern bool forceRefresh;
extern volatile bool girderRunning;
extern st_mqttClient mqtt;
extern WidgetManager widgets;

using namespace std::chrono;

Matrix *matrix;

int msDuration(steady_clock::time_point start,
  steady_clock::time_point end)
{
  return duration_cast<milliseconds>(end - start).count();
}

class RenderTimer : public wxTimer
{
  Matrix* matrix;

public:
  RenderTimer(Matrix* matrix) : wxTimer() {
    RenderTimer::matrix = matrix;
  }

  void Notify() override {
    if (matrix->IsUpdated()) {
      matrix->Refresh();
    }
  }

  void start() {
    wxTimer::Start(SIM_RENDER_INTERVAL_MS);
  }
};

class Frame : public wxFrame
{
private:
  RenderTimer* rTimer;
  wxTimer* loopTimer;
  steady_clock::time_point startupTime;

public:
  Frame() : wxFrame((wxFrame *)NULL, -1, wxT("SmartGirder Simulation"), wxDefaultPosition, wxSize(SIM_DISPLAY_WIDTH,SIM_DISPLAY_HEIGHT))
  {
    wxBoxSizer* sizer = new wxBoxSizer(wxHORIZONTAL);
    matrix = new Matrix(this);
    sizer->Add(matrix, 1, wxEXPAND);
    SetSizer(sizer);

    rTimer = new RenderTimer(matrix);
    loopTimer = new wxTimer(this, 1);
    Connect(wxEVT_TIMER, wxCommandEventHandler(Frame::mainLoop));

    Show();
    rTimer->start();
    startupTime = steady_clock::now();
  }

  ~Frame() { delete rTimer; }

  Matrix* getMatrix(void) { return matrix; }

  void timerStart() {
    loopTimer->Start(SIM_UPDATE_INTERVAL_MS);
  }

  void mqttCheck()
  {
    int rc = mosquitto_loop(mqtt.client, 0, 1);
    if (rc)
    {
      mqtt.connected = false;

      _error("MQTT connection error, rc=%d", rc);
      if (rc == MOSQ_ERR_ERRNO)
      {
        _error("got errno %d on system call", errno);
        girderRunning = false;
      }

      _error("reconnecting");
      sleep(MQTT_CONNECT_WAIT);
      mosquitto_reconnect(mqtt.client);
    }
  }

  void mainLoop(wxCommandEvent& event)
  {
    static auto mqttTime = steady_clock::now();
    auto now = steady_clock::now();

    if (msDuration(startupTime, now) < 1000) {
      mqttCheck();
      mqttTime = now;
    }
    else if (msDuration(mqttTime, now) > 1000) {
      mqttCheck();
      mqttTime = now;
    }

    displayClock();
    widgets.checkResetUpdateBrightness(forceRefresh);

    if (forceRefresh)
    {
      _log("forcing dashboard refresh");
      displayClock(true);
      displayDashboard();
      forceRefresh = false;
    }

    widgets.checkUpdate();
  }

  void onClose(wxCloseEvent& evt)
  {
    rTimer->Stop();
    evt.Skip();
  }

  DECLARE_EVENT_TABLE()
};

BEGIN_EVENT_TABLE(Frame, wxFrame)
EVT_CLOSE(Frame::onClose)
END_EVENT_TABLE()

class SmartGirder : public wxApp
{
  Frame* frame;
  bool OnInit() override;
};

IMPLEMENT_APP(SmartGirder)

bool SmartGirder::OnInit()
{
  srand(time(NULL));

  frame = new Frame();
  frame->Show();

  initLogger();
  _log("starting up");

  if (!setupSimulatedDisplay(frame->getMatrix())) {
    _error("failed to initialize display, exiting");
    return false;
  }
  setupDashboard();
  matrix->Refresh();

  mqtt.connected = false;
  if (!createMqttClient())
  {
    _error("unable to build client, exiting");
    girderRunning = false;
  }
  else
  {
    mosquitto_lib_init();
    mqttConnect();
  }
  frame->timerStart();

  return true;
}

#endif