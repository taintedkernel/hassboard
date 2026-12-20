#include "weatherwidget.h"

#include <array>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <set>
#include <thread>

unsigned renderCalls = 0;
unsigned fullRenderCalls = 0;
unsigned iconRenderCalls = 0;
unsigned incrementalRenderCalls = 0;
std::string loadedIcon;

DashboardWidget::DashboardWidget(const char *) {}
void DashboardWidget::setText(char *) {}
void DashboardWidget::setActive(bool visible) { active = visible; }
int DashboardWidget::renderText() { return 0; }
void DashboardWidget::checkUpdate() {}
void DashboardWidget::render() { ++fullRenderCalls; }
void DashboardWidget::renderIcon() {
  ++renderCalls;
  ++iconRenderCalls;
}
void DashboardWidget::renderIconChanges(const uint8_t *, const uint8_t *) {
  ++renderCalls;
  ++incrementalRenderCalls;
}

void DashboardWidget::updateIcon(std::string icon)
{
  loadedIcon = icon;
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
  for (auto weather : {WEATHER_RAINY, WEATHER_POURING, WEATHER_STORMY,
                       WEATHER_SNOWY, WEATHER_SNOWY_RAINY, WEATHER_RAINY_SNOWY}) {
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

template <typename Animation>
void testSnowDrops(weatherType condition, bool mixed)
{
  std::array<uint8_t, 32 * 25 * 3> image;
  std::array<uint8_t, 32 * 25 * 3> original;
  original.fill(16);
  image = original;
  AnimatedConfig config(image.data(), original.data(), 32, 25, condition);
  Animation animation;
  animation.gen.seed(12345);
  animation.config(config);
  assert(animation.dropCount() == Animation::dropsMax);

  bool sawSnow = false, sawRain = false, sawMotion = false;
  auto previous = image;
  for (unsigned frame = 0; frame < 1000; ++frame) {
    image = original;
    animation.updateAnimation();
    assert(animation.dropCount() == Animation::dropsMax);
    sawMotion |= image != previous;
    previous = image;

    for (unsigned y = 0; y < 25; ++y) {
      for (unsigned x = 0; x < 32; ++x) {
        const auto idx = 3 * (y * 32 + x);
        if (image[idx] == 16 && image[idx + 1] == 16 && image[idx + 2] == 16)
          continue;
        assert(x >= animation.bounds.xTop && x <= animation.bounds.xBot);
        assert(y >= animation.bounds.yTop && y <= animation.bounds.yBot);
        if (image[idx] == image[idx + 1] && image[idx + 1] == image[idx + 2])
          sawSnow = true;
        else
          sawRain = true;
      }
    }
  }
  assert(sawSnow && sawMotion);
  assert(sawRain == mixed);

  animation.config(config);
  assert(animation.dropCount() == Animation::dropsMax);
}

void testSlowDrop()
{
  std::array<uint8_t, 32 * 25 * 3> image{};
  std::array<uint8_t, 32 * 25 * 3> original{};
  AnimatedConfig config(image.data(), original.data(), 32, 25, WEATHER_SNOWY);
  config.setBounds(Bounds(8, 15, 27, 23));
  config.setPixelGen(&RainAnimation::pixelGenX, &RainAnimation::pixelGenY);
  GenericDrop drop(0, config, 2);
  drop.init(12, 16, 1);
  const auto initial = image;

  image = original;
  drop.move();
  assert(image == initial);

  image = original;
  drop.move();
  assert(image != initial);
  assert(image[3 * (16 * 32 + 12)] == 0);
  assert(image[3 * (17 * 32 + 12)] != 0);
}

void testSnowflakeShape()
{
  std::array<uint8_t, 32 * 25 * 3> image{};
  std::array<uint8_t, 32 * 25 * 3> original{};
  AnimatedConfig config(image.data(), original.data(), 32, 25, WEATHER_SNOWY);
  SnowAnimation animation;
  animation.dropDistX = distrib(12, 12);
  animation.dropDistY = distrib(18, 18);
  animation.config(config);
  image = original;
  std::unique_ptr<GenericDrop> drop(animation.makeDrop(false));
  assert(drop->size() == 5);

  for (unsigned y = 0; y < 25; ++y) {
    for (unsigned x = 0; x < 32; ++x) {
      const bool inSnowflake = (y == 18 && x >= 11 && x <= 13) ||
          (x == 12 && y >= 17 && y <= 19);
      assert((image[3 * (y * 32 + x)] != 0) == inSnowflake);
    }
  }
}

template <typename Animation>
class RecordingSnowAnimation : public Animation
{
public:
  std::vector<uint8_t> columns;

  GenericDrop* makeDrop(bool inCloud) override {
    std::fill(this->conf.image,
        this->conf.image + this->conf.imgWidth * this->conf.imgHeight * 3, 0);
    auto drop = Animation::makeDrop(inCloud);
    unsigned first = this->conf.imgWidth, last = 0;
    for (unsigned x = 0; x < this->conf.imgWidth; ++x) {
      const auto index = 3 * (18 * this->conf.imgWidth + x);
      if (this->conf.image[index] || this->conf.image[index + 1] ||
          this->conf.image[index + 2]) {
        first = std::min(first, x);
        last = x;
      }
    }
    assert(first <= last);
    columns.push_back((first + last) / 2);
    return drop;
  }
};

template <typename Animation>
void testSnowSpacing(weatherType condition)
{
  std::array<uint8_t, 32 * 25 * 3> image{};
  std::array<uint8_t, 32 * 25 * 3> original{};
  AnimatedConfig config(image.data(), original.data(), 32, 25, condition);
  RecordingSnowAnimation<Animation> animation;
  animation.dropDistY = distrib(18, 18);
  animation.dropDistYCloud = distrib(18, 18);

  animation.gen.seed(12345);
  animation.config(config);
  const auto initialColumns = animation.columns;
  std::set<uint8_t> distinct(initialColumns.begin(), initialColumns.end());
  assert(distinct.size() == Animation::dropsMax);
  assert(*distinct.rbegin() - *distinct.begin() >= 12);
  unsigned adjacent = 0;
  for (auto it = std::next(distinct.begin()); it != distinct.end(); ++it)
    adjacent += *it - *std::prev(it) == 1;
  assert(adjacent <= 2);

  animation.columns.clear();
  animation.gen.seed(12345);
  animation.config(config);
  assert(animation.columns == initialColumns);

  animation.columns.clear();
  for (unsigned frame = 0; frame < 50 && animation.columns.size() < 8; ++frame)
    animation.updateAnimation();
  assert(animation.columns.size() >= 8);
  std::set<uint8_t> replacements(animation.columns.begin(), animation.columns.end());
  assert(replacements.size() >= 5);
  assert(*replacements.rbegin() - *replacements.begin() >= 10);

  animation.columns.clear();
  animation.dropDistX = distrib(12, 12);
  animation.config(config);
  assert(animation.columns.size() == Animation::dropsMax);
  for (auto column : animation.columns)
    assert(column == 12);
  const auto hold = animation.columnDropHold[12 - animation.bounds.xTop];
  assert(hold > 0);
  animation.updateAnimation();
  assert(animation.columnDropHold[12 - animation.bounds.xTop] < hold);
  assert(animation.dropCount() == Animation::dropsMax);
}

void testSnowAnimationFramework()
{
  static WeatherWidget widget("snow-animation-test");
  auto snow = widget.getAnimation(WEATHER_SNOWY);
  auto mixed = widget.getAnimation(WEATHER_SNOWY_RAINY);
  assert(snow != nullptr);
  assert(mixed != nullptr);
  assert(snow != mixed);
  assert(mixed == widget.getAnimation(WEATHER_RAINY_SNOWY));

  for (auto condition : {WEATHER_SNOWY, WEATHER_SNOWY_RAINY,
                         WEATHER_RAINY_SNOWY, WEATHER_SNOWY}) {
    widget.updateWeather(condition);
    assert(loadedIcon == ICON_WEATHER_RAINY);
    auto animation = widget.getAnimation(condition);
    assert(animation->isInit());
    assert(animation->getUpdatePeriod().count() > 0);
    widget.doImageUpdate();
  }
}

void testWeatherImageReplacement()
{
  static WeatherWidget widget("weather-image-test");
  const weatherType conditions[] = {
    WEATHER_CLOUDY, WEATHER_CLOUDY, WEATHER_RAINY, WEATHER_POURING,
    WEATHER_SNOWY, WEATHER_SNOWY_RAINY, WEATHER_RAINY_SNOWY,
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
  const auto previousFullCalls = fullRenderCalls;
  const auto start = steady_clock::now();
  for (unsigned attempt = 0; attempt < 1000; ++attempt)
    widget.doImageUpdate();
  const auto elapsed = duration_cast<milliseconds>(steady_clock::now() - start);
  const auto rendered = renderCalls - previousCalls;
  assert(rendered >= 1);
  assert(rendered <= 1 + elapsed.count() / 100);
  assert(fullRenderCalls == previousFullCalls);
}

void testInactiveWeatherAnimation()
{
  static WeatherWidget widget("inactive-weather-test");
  widget.updateWeather(WEATHER_SNOWY);
  widget.setActive(false);
  const auto previousCalls = renderCalls;
  const auto previousIconCalls = iconRenderCalls;
  const auto previousIncrementalCalls = incrementalRenderCalls;
  widget.doImageUpdate();
  assert(renderCalls == previousCalls);

  widget.setActive(true);
  widget.doImageUpdate();
  assert(renderCalls == previousCalls + 1);
  assert(iconRenderCalls == previousIconCalls + 1);

  std::this_thread::sleep_for(MINIMUM_RENDER_INTERVAL_MS + 5ms);
  widget.doImageUpdate();
  assert(incrementalRenderCalls == previousIncrementalCalls + 1);
}

int main()
{
  testInactiveAnimation();
  testDropPopulation<RainAnimation>(WEATHER_RAINY);
  testDropPopulation<PouringAnimation>(WEATHER_POURING);
  testColorPalettes();
  testSnowAnimationFramework();
  testSnowDrops<SnowAnimation>(WEATHER_SNOWY, false);
  testSnowDrops<SnowyRainAnimation>(WEATHER_SNOWY_RAINY, true);
  testSnowDrops<SnowyRainAnimation>(WEATHER_RAINY_SNOWY, true);
  testSlowDrop();
  testSnowflakeShape();
  testSnowSpacing<SnowAnimation>(WEATHER_SNOWY);
  testSnowSpacing<SnowyRainAnimation>(WEATHER_SNOWY_RAINY);
  testSnowSpacing<SnowyRainAnimation>(WEATHER_RAINY_SNOWY);
  testWeatherImageReplacement();
  testWeatherRenderThrottle();
  testInactiveWeatherAnimation();
  std::cout << "Animation checks passed: inactive updates, drop caps, palettes, snow spacing and movement, replacement, and weather render throttle.\n";
}