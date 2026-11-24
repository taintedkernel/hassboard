#include "weatherwidget.h"

#include <array>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <set>

unsigned renderCalls = 0;

DashboardWidget::DashboardWidget(const char *) {}
void DashboardWidget::setText(char *) {}
int DashboardWidget::renderText() { return 0; }
void DashboardWidget::checkUpdate() {}
void DashboardWidget::render() { ++renderCalls; }
void DashboardWidget::renderIcon() {}

void DashboardWidget::updateIcon(std::string)
{
  static std::array<uint8_t, 32 * 25 * 3> image{};
  image.fill(16);
  iWidth = 32;
  iHeight = 25;
  iImage = image.data();
}

void _debug(const char *, ...) {}
void _warn(const char *, ...) {}
void _warn(std::string, ...) {}
void _error(const char *format, ...) {
  if (strcmp(format, "unable to find storm image %s") != 0)
    std::abort();
}
void _error(std::string, ...) { std::abort(); }
std::string methodName(const std::string& method, std::string) { return method; }

class CountingWidget : public AnimatedWidget
{
public:
  unsigned updates = 0;

  CountingWidget() : AnimatedWidget("test") {
    setImageUpdatePeriod(1ms);
  }

  void setVisible(bool visible) { active = visible; }
  void doImageUpdate() override { ++updates; }
};

void testInactiveAnimation()
{
  CountingWidget widget;
  widget.setVisible(false);
  for (unsigned iteration = 0; iteration < 1000; ++iteration)
    widget.checkUpdate();
  assert(widget.updates == 0);

  widget.setVisible(true);
  widget.checkUpdate();
  assert(widget.updates == 1);

  widget.setVisible(false);
  for (unsigned iteration = 0; iteration < 1000; ++iteration)
    widget.checkUpdate();
  assert(widget.updates == 1);
}

template <typename Animation>
void testDropPopulation(weatherType weather)
{
  std::array<uint8_t, 32 * 25 * 3> image{};
  std::array<uint8_t, 32 * 25 * 3> original{};
  AnimatedConfig config(image.data(), original.data(), 32, 25, weather);
  Animation animation;
  animation.gen.seed(12345);
  animation.config(config);
  assert(animation.dropCount() == Animation::dropsStart);
  assert(animation.columnDropHold.size() ==
      size_t(animation.bounds.xBot - animation.bounds.xTop + 1));

  for (unsigned frame = 0; frame < 10000; ++frame) {
    animation.updateAnimation();
    assert(animation.dropCount() <= Animation::dropsMax);
  }
  assert(animation.dropCount() == Animation::dropsMax);

  animation.config(config);
  assert(animation.dropCount() == Animation::dropsStart);
}

void testColorPalettes()
{
  for (auto weather : {WEATHER_RAINY, WEATHER_POURING, WEATHER_STORMY}) {
    std::set<unsigned long> palette;
    for (const auto& color : weatherColors(weather))
      palette.insert(std::stoul(color, nullptr, 16));

    std::set<unsigned long> sampled;
    for (unsigned sample = 0; sample < 1000; ++sample) {
      auto color = getRandomColor(weather);
      unsigned long packed = (unsigned(color.r) << 16) |
          (unsigned(color.g) << 8) | unsigned(color.b);
      assert(palette.contains(packed));
      sampled.insert(packed);
    }
    assert(sampled.size() > 1);
  }
}

void testWeatherImageReplacement()
{
  static WeatherWidget widget("weather-image-test");
  const weatherType conditions[] = {
    WEATHER_CLOUDY, WEATHER_CLOUDY, WEATHER_RAINY, WEATHER_POURING,
    WEATHER_CLOUDY, WEATHER_RAINY
  };
  for (unsigned iteration = 0; iteration < 1000; ++iteration) {
    for (auto condition : conditions) {
      widget.updateWeather(condition);
      widget.doImageUpdate();
    }
  }
}

void testWeatherRenderThrottle()
{
  static WeatherWidget widget("weather-throttle-test");
  widget.updateWeather(WEATHER_POURING);
  const auto previousCalls = renderCalls;
  const auto start = steady_clock::now();
  for (unsigned attempt = 0; attempt < 1000; ++attempt)
    widget.doImageUpdate();
  const auto elapsed = duration_cast<milliseconds>(steady_clock::now() - start);
  const auto rendered = renderCalls - previousCalls;
  assert(rendered >= 1);
  assert(rendered <= 1 + elapsed.count() / 100);
}

int main()
{
  testInactiveAnimation();
  testDropPopulation<RainAnimation>(WEATHER_RAINY);
  testDropPopulation<PouringAnimation>(WEATHER_POURING);
  testColorPalettes();
  testWeatherImageReplacement();
  testWeatherRenderThrottle();
  std::cout << "Animation checks passed: inactive updates, drop caps, palettes, replacement, and 100 ms weather render throttle.\n";
}