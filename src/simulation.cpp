#include "smartgirder.h"

#ifdef _SIMULATE

#include <cstdlib>
#include <ctime>
#include <memory>
#include <utility>

#include <wx/wx.h>
#include <wx/sizer.h>
#include <wx/timer.h>

#include "dashboard.h"
#include "display.h"
#include "logger.h"
#include "matrix.h"
#include "mqtt.h"
#include "simulationmqtt.h"
#include "widgetmanager.h"

#define SIM_UPDATE_INTERVAL_MS 5
#define SIM_RENDER_INTERVAL_MS 16

extern bool forceRefresh;
extern volatile bool girderRunning;
extern st_mqttClient mqtt;
extern WidgetManager widgets;

using namespace std::chrono;

Matrix *matrix;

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
  std::unique_ptr<SimulationMqtt> mqttLoop;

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
  }

  ~Frame() {
    stopMqtt();
    delete loopTimer;
    delete rTimer;
  }

  Matrix* getMatrix(void) { return matrix; }

  void timerStart() {
    loopTimer->Start(SIM_UPDATE_INTERVAL_MS);
  }

  bool startMqtt()
  {
    mqttLoop = std::make_unique<SimulationMqtt>([this](SimulationMqtt::Callback callback) {
      CallAfter(std::move(callback));
    });
    return mqttLoop->start();
  }

  void stopMqtt()
  {
    loopTimer->Stop();
    rTimer->Stop();
    mqttLoop.reset();
  }

  void mainLoop(wxCommandEvent& event)
  {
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
    girderRunning = false;
    stopMqtt();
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

  if (!frame->startMqtt()) {
    _error("unable to start MQTT, exiting");
    frame->Destroy();
    return false;
  }
  frame->timerStart();

  return true;
}

#endif