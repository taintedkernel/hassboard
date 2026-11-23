#ifndef SMARTGIRDER_H
#define SMARTGIRDER_H

#include <chrono>
#include <cstdint>

using namespace std::literals;
using std::chrono::milliseconds;
using std::chrono::steady_clock;
using std::chrono::system_clock;
using std::chrono::time_point;

int run(int argc, char **argv);

#endif