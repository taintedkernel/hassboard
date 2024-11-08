#ifndef SMARTGIRDER_H
#define SMARTGIRDER_H

#include <chrono>

using namespace std::literals;
using std::chrono::milliseconds;
using std::chrono::steady_clock;
using std::chrono::system_clock;
using std::chrono::time_point;

#define _SIMULATE

#ifdef _SIMULATE
#include <wx/wx.h>
#include <wx/sizer.h>
#include <wx/timer.h>
#endif

class Frame;
class Matrix;

class SmartGirder : public wxApp
{
  Frame* frame;

  bool OnInit();

public:
  Matrix* GetMatrix();
};

#endif