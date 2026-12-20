#ifndef WEATHERWIDGET_H
#define WEATHERWIDGET_H

#include "animatedwidget.h"
#include "dynamicwidget.h"
#include "datetime.h"
#include "weather.h"
#include "logger.h"

#include <png++/png.hpp>
#include <sys/stat.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <cstdlib>
#include <random>
#include <string>
#include <ranges>
#include <tuple>
#include <functional>

#define MINIMUM_RENDER_INTERVAL_MS 20ms

using rgb_matrix::Color;
using std::vector;
using std::string;


class SunAnimation : public AnimationBase
{
private:
  uint8_t width;
  vector<int> rays;
};

//
// [===--- RainAnimation ---===]
//
// Class to define parameters for a rain
// animation graphic. Built mostly upon a
// "DropAnimation" base class, which does
// most of the heavy lifting.
//
// We set some bounds for the rain drop
// animation rendering, number of drops
// to render and an animation speed. Some
// of these may be dynamic in the future
// based upon real-time sensor data.
//
class RainAnimation :
    public DropAnimation, AnimationBase
{
public:
  uint8_t boundWidth;

  // Maximum number of drops for the animation
  static const uint8_t dropsMax = 10;
  // Number of drops to start the animation
  static const uint8_t dropsStart = 2;

  const Bounds bounds = Bounds(8, 15, 27, 23);
  const milliseconds rainyUpdatePeriodMs = 100ms;
  vector<uint8_t> columnDropHold;
  uint8_t maxDropAttempts = 50;

  std::mt19937 gen{std::random_device{}()};
  distrib dropDistX, dropDistY, dropDistYCloud, dropSize;

  // Initialize our seed & distribution sampling bounds
  RainAnimation()
  {
    dropDistX = distrib(bounds.xTop, bounds.xBot);
    dropDistY = distrib(bounds.yTop, bounds.yBot);
    dropDistYCloud = distrib(bounds.yTop - 5, bounds.yTop);
    dropSize = distrib(2, 3);
    boundWidth = bounds.xBot - bounds.xTop + 1;
    columnDropHold = vector<uint8_t>(boundWidth, 0);
  }

  // Functions to generate pixel coordinates from an index
  static int8_t pixelGenX(int8_t idx) { return 0; }
  static int8_t pixelGenY(int8_t idx) { return -1 * idx; }

  // Create a new raindrop
  GenericDrop* makeDrop(bool inCloud = true)
  {
    // _debug(__METHOD__);
    // for (auto i=0; i<columnDropHold.size(); i++) {
      // _debug("columnDropHold[%d]=%d", i, columnDropHold[i]);
    // }

    // Try to space raindrops out to avoid clumping, which
    // tends to occur when using strictly random spacing.
    // This is a naive approach, if random dX isn't valid
    // then just try again, up until an attempt limit.
    //
    // With some additional logic we could optimize this,
    // tracking the previous guesses to cap the max number
    // of attempts to the total number of possible options.
    //
    // But it would likely be somewhat complicated, having
    // to change the random distribution bounds after each
    // attempt; may not be worth the effort.
    uint8_t count = 0;
    uint8_t dX = (uint8_t)dropDistX(gen);
    while (columnDropHold[dX-bounds.xTop] > 0 &&
        (dX-bounds.xTop > 1 && columnDropHold[dX-bounds.xTop-1] > 0) &&
        (dX-bounds.xTop < bounds.xBot - bounds.xTop && columnDropHold[dX-bounds.xTop+1] > 0) &&
        count++ < maxDropAttempts) {
      dX = (uint8_t)dropDistX(gen);
    }
    uint8_t size = (uint8_t)dropSize(gen);
    uint8_t dY = inCloud ? (uint8_t)dropDistYCloud(gen) :
      (uint8_t)dropDistY(gen);

    // _debug("RainAnimation::makeDrop(): choosing dX=%d, dY=%d, size=%d, iterations=%d", dX, dY, size, count);

    // Mark off some rough boundries to prevent
    // other raindrops from spawning nearby
    // Note: This still needs to take into account dY
    if (dX > bounds.xTop)
      columnDropHold[dX-bounds.xTop-1] = size+5;
    columnDropHold[dX-bounds.xTop] = size+5;
    if (dX < bounds.xBot)
      columnDropHold[dX-bounds.xTop+1] = size+5;

    GenericDrop *drop = new GenericDrop(dropId++, conf);
    drop->init(dX, dY, size);
    return drop;
  }

  // Prepare an animation
  virtual void config(AnimatedConfig& animConf)
  {
    // Set bounds for our rain animation, pass
    // config to parent DropAnimation class
    animConf.setBounds(bounds);
    animConf.setPixelGen(&pixelGenX, &pixelGenY);
    configDrop(animConf);

    // Create some raindrops, starting with a low number
    for (auto i=0; i<dropsStart; i++) {
      addDrop(true);
    }
  }

  // How frequently we update our animation
  virtual milliseconds getUpdatePeriod() {
    return milliseconds(rainyUpdatePeriodMs);
  }

  void tempRender(int x, int y, int color=1)
  {
    uint8_t r = 0, g = 0, b = 0;

    if (color == 1) r=128;
    else if (color == 2) g=128;
    else if (color == 3) b=128;
    else {r=32; g=32; b=32;}

    conf.image[3 * (y * conf.imgWidth + x)] = r;
    conf.image[3 * (y * conf.imgWidth + x) + 1] = g;
    conf.image[3 * (y * conf.imgWidth + x) + 2] = b;
  }

  // Update the animation, eg: move the raindrops
  // and update the "padding" for the columns, if any
  void updateAnimation()
  {
    // Add an additional drop if we are not at our max yet
    if (dropCount() < dropsMax)
      addDrop(true);

    updateDropAnimation();
    for (uint16_t i=0; i<columnDropHold.size(); i++)
    {
      columnDropHold[i] = std::max(columnDropHold[i] - 1, 0);
      for (uint16_t j=columnDropHold[i]; j>1; j--) {
        // tempRender(bounds.xTop + i, bounds.yTop - j, 3);
      }
    }
  }
};

class PouringAnimation : public RainAnimation
{
public:
  static const uint8_t dropsMax = 30;
  static const uint8_t dropsStart = 4;
  const milliseconds pouringUpdatePeriodMs = 10ms;

  // Prepare an animation
  void config(AnimatedConfig& animConf)
  {
    // Set bounds for our rain animation, pass
    // config to parent DropAnimation class
    animConf.setBounds(bounds);
    animConf.setPixelGen(&pixelGenX, &pixelGenY);
    configDrop(animConf);

    // Create some raindrops
    for (auto i=0; i<dropsStart; i++) {
      addDrop(false);
    }
  }

  // How frequently we update our animation
  virtual milliseconds getUpdatePeriod() {
    return milliseconds(pouringUpdatePeriodMs);
  }

  // Update the animation, eg: move the raindrops
  // and update the "padding" for the columns, if any
  void updateAnimation()
  {
    updateDropAnimation();
    for (uint16_t i=0; i<columnDropHold.size(); i++) {
      columnDropHold[i] = std::max(columnDropHold[i] - 1, 0);
    // for (auto i=0; i<dropsStart; i++) {
      if (dropCount() < dropsMax)
        addDrop(true);
    }
  }
};

class LightningRainAnimation :
    public DropAnimation, AnimationBase
{
public:
  static const uint8_t dropsMax = 16;
  const Bounds bounds = Bounds(8, 15, 27, 23);
  const milliseconds imageUpdatePeriodMs = 50ms;
  // const milliseconds imageRainPeriodMs = 200ms;

  uint16_t frame = 0;
  std::mt19937 gen{std::random_device{}()};
  distrib dropDistX, dropDistY, dropDistYCloud, dropSize;
  uint8_t *lImage;
  uint32_t lWidth, lHeight;

  LightningRainAnimation()
  {
    dropDistX = distrib(bounds.xTop, bounds.xBot);
    dropDistY = distrib(bounds.yTop, bounds.yBot);
    dropDistYCloud = distrib(bounds.yTop - 5, bounds.yTop);
    dropSize = distrib(2, 3);

    // Load lightning bolt image into buffer
    png::image<png::rgb_pixel> imagePNG;
    struct stat buffer;

    if (stat(ICON_LIGHTNING_BOLT, &buffer) == 0) {
      imagePNG.read(ICON_LIGHTNING_BOLT);
    } else {
      _error("unable to find storm image %s", ICON_LIGHTNING_BOLT);
      return;
    }

    // _log(ICON_LIGHTNING_BOLT);
    lWidth = imagePNG.get_width();
    lHeight = imagePNG.get_height();
    // printf("width: %d, height: %d\n", lWidth, lHeight);
    lImage = (uint8_t *)malloc(lWidth * lHeight * 3 * sizeof(uint8_t));
    if (lImage == NULL) {
      _error("unable to allocate buffer for icon, aborting");
      return;
    }
    // _log(__METHOD__);
    // _log("width: %d, height: %d", lWidth, lHeight);
    // _log("width: %d, height: %d", imagePNG.get_width(), imagePNG.get_height());

    uint16_t idx = 0;
    for (uint16_t y = 0; y < lHeight; y++) {
      for (uint16_t x = 0; x < lWidth; x++) {
        png::rgb_pixel pixel = imagePNG.get_pixel(x, y);
        lImage[idx++] = pixel.red;
        lImage[idx++] = pixel.green;
        lImage[idx++] = pixel.blue;
      }
    }
  }

  // Functions to generate pixel coordinates from an index
  static int8_t pixelGenX(int8_t idx) { return 0; }
  static int8_t pixelGenY(int8_t idx) { return -1 * idx; }

  GenericDrop* makeDrop(bool inCloud = true)
  {
    auto dX = (uint8_t)dropDistX(gen);
    auto dY = inCloud ? (uint8_t)dropDistYCloud(gen) :
      (uint8_t)dropDistY(gen);
    auto size = (uint8_t)dropSize(gen);

    GenericDrop *drop = new GenericDrop(dropId++, conf);
    drop->init(dX, dY, size);
    return drop;
  }

  // Prepare an animation
  void config(AnimatedConfig& animConf)
  {
    // Set bounds for our rain animation, pass
    // config to parent DropAnimation class
    animConf.setBounds(bounds);
    animConf.setPixelGen(&pixelGenX, &pixelGenY);
    configDrop(animConf);

    // Create some drops
    for (auto i=0; i<dropsMax; i++) {
      addDrop(false);
    }
  }

  // How frequently we update our animation
  milliseconds getUpdatePeriod() {
    return milliseconds(imageUpdatePeriodMs);
  }

  void updateBackground(bool drawLightning)
  {
    // _log("updateBackground(%d)", drawLightning);

    uint8_t *origImage = (uint8_t *)conf.origImage;
    uint8_t *image = (uint8_t *)conf.image;
    uint16_t idx = 0;
    for (uint16_t y = 0; y < lHeight; y++) {
      for (uint16_t x = 0; x < lWidth; x++)
      {
        idx = 3 * (y * lWidth + x);
        if (lImage[idx] == 0 &&
            lImage[idx+1] == 0 &&
            lImage[idx+2] == 0)
          continue;

        // _log("x,y: %d,%d; image[idx:+2]: %d, %d, %d; lImage[idx:+2]: %d, %d, %d", x, y, image[idx], image[idx+1], image[idx+2], lImage[idx], lImage[idx+1], lImage[idx+2]);

        if (drawLightning) {
          memcpy(image+idx, lImage+idx, sizeof(uint8_t)*3);
          memcpy(origImage+idx, lImage+idx, sizeof(uint8_t)*3);
        } else {
          memset(image+idx, 0, sizeof(uint8_t)*3);
          memset(origImage+idx, 0, sizeof(uint8_t)*3);
        }
      }
    }
  }

  void updateAnimation()
  {
    frame++;

    // Move the raindrops
    updateDropAnimation();

    // Animate/toggle the lightning bolt flash
    if (frame % 15 == 0)
      updateBackground(true);
    if (frame % 15 == 1)
      updateBackground(false);
    if (frame % 15 == 2)
      updateBackground(true);
    if (frame % 15 == 3)
      updateBackground(false);
  }
};

//
// [===--- SnowAnimation ---===]
//
// Class to define parameters for a snow
// animation graphic. Built mostly upon a
// "DropAnimation" base class, which does
// most of the heavy lifting.
//
class SnowAnimation :
    public DropAnimation, public AnimationBase
{
public:
  static const uint8_t dropsMax = 8;
  const Bounds bounds = Bounds(8, 15, 27, 23);
  const milliseconds imageUpdatePeriodMs = 100ms;
  std::mt19937 gen{std::random_device{}()};
  distrib dropDistX{bounds.xTop + 1, bounds.xBot - 1};
  distrib dropDistY{bounds.yTop, bounds.yBot};
  distrib dropDistYCloud{bounds.yTop - 5, bounds.yTop - 1};
  vector<uint8_t> columnDropHold =
      vector<uint8_t>(bounds.xBot - bounds.xTop + 1, 0);

  static int8_t pixelGenX(int8_t idx) {
    static const int8_t offsets[] = {0, -1, 1, 0, 0};
    return offsets[idx];
  }

  static int8_t pixelGenY(int8_t idx) {
    static const int8_t offsets[] = {0, 0, 0, -1, 1};
    return offsets[idx];
  }

  GenericDrop* makePrecipitation(bool inCloud, bool snow, uint8_t moveEvery)
  {
    vector<uint8_t> candidates;
    uint8_t lowestHold = UINT8_MAX;
    for (int x = dropDistX.min(); x <= dropDistX.max(); ++x) {
      const auto hold = columnDropHold[x - bounds.xTop];
      if (hold < lowestHold) {
        lowestHold = hold;
        candidates.clear();
      }
      if (hold == lowestHold)
        candidates.push_back(x);
    }
    const auto x = candidates[distrib(0, candidates.size() - 1)(gen)];

    // Favor columns away from recent spawns, while allowing reuse when full.
    for (int offset = -2; offset <= 2; ++offset) {
      const int column = x + offset;
      if (column < bounds.xTop || column > bounds.xBot)
        continue;
      const uint8_t hold = 8 - 3 * std::abs(offset);
      auto& currentHold = columnDropHold[column - bounds.xTop];
      currentHold = std::max(currentHold, hold);
    }

    AnimatedConfig dropConf = conf;
    dropConf.weather = snow ? WEATHER_SNOWY : WEATHER_RAINY;
    dropConf.setPixelGen(snow ? &pixelGenX : &RainAnimation::pixelGenX,
                         snow ? &pixelGenY : &RainAnimation::pixelGenY);

    auto drop = new GenericDrop(dropId++, dropConf, moveEvery);
    drop->init(x,
        inCloud ? dropDistYCloud(gen) : dropDistY(gen), snow ? 5 : 3);
    return drop;
  }

  GenericDrop* makeDrop(bool inCloud = true) override {
    return makePrecipitation(inCloud, true, 1);
  }

  // Prepare an animation
  void config(AnimatedConfig& animConf) override
  {
    animConf.setBounds(bounds);
    configDrop(animConf);
    std::fill(columnDropHold.begin(), columnDropHold.end(), 0);
    for (auto i = 0; i < dropsMax; ++i)
      addDrop(false);
  }

  // How frequently we update our animation
  milliseconds getUpdatePeriod() override {
    return milliseconds(imageUpdatePeriodMs);
  }

  void updateAnimation() override {
    for (auto& hold : columnDropHold)
      if (hold > 0)
        --hold;
    updateDropAnimation();
  }
};

class SnowyRainAnimation : public SnowAnimation
{
  bool nextSnow = true;
  const milliseconds imageUpdatePeriodMs = 100ms;

public:
  void config(AnimatedConfig& animConf) override {
    nextSnow = true;
    SnowAnimation::config(animConf);
  }

  GenericDrop* makeDrop(bool inCloud = true) override {
    const bool snow = nextSnow;
    nextSnow = !nextSnow;
    return makePrecipitation(inCloud, snow, snow ? 2 : 1);
  }

  milliseconds getUpdatePeriod() override {
    return imageUpdatePeriodMs;
  }
};

//
// [===--- WeatherWidget ---===]
//
// A class to wrap up weather-specific logic (lookups,
// translations) and animations for different weather
// conditions/types. We use a single instance of this
// for weather rendering, and update the icon/animation
// based upon the weather condition.
//
class WeatherWidget : public AnimatedWidget
{
public:
  enum weatherMotionType{MOTION_NONE, MOTION_RAIN, MOTION_SNOW};

private:
  // General configuration
  weatherType weather;
  AnimatedConfig aConf;
  const uint8_t *iImageOrig = nullptr;
  vector<uint8_t> previousFrame;
  bool firstAnimationFrame = false;
  static constexpr milliseconds minimumRenderInterval = MINIMUM_RENDER_INTERVAL_MS;
  steady_clock::time_point lastRenderTime{};

  // Animations & management
  LightningRainAnimation aStorm;
  PouringAnimation aPouring;
  RainAnimation aRain;
  SnowAnimation aSnow;
  SnowyRainAnimation aSnowyRain;
  SunAnimation aSun;
  std::map<weatherType, AnimationBase*> animationMap;

public:
  WeatherWidget(const char *name) : AnimatedWidget(name) {
    animationMap[WEATHER_POURING] = (AnimationBase*)&aPouring;
    animationMap[WEATHER_RAINY] = (AnimationBase*)&aRain;
    animationMap[WEATHER_SNOWY] = &aSnow;
    animationMap[WEATHER_SNOWY_RAINY] = &aSnowyRain;
    animationMap[WEATHER_RAINY_SNOWY] = &aSnowyRain;
    animationMap[WEATHER_SUNNY] = (AnimationBase*)&aSun;
    animationMap[WEATHER_STORMY] = (AnimationBase*)&aStorm;
  }

  AnimationBase* getAnimation(weatherType weather)
  {
    if ( auto anim = animationMap.find(weather);
        anim != animationMap.end() )
      return anim->second;
    return NULL;
  }

  // Find our weather enum type from a NWS condition
  // string and update our widget based on that
  void updateWeather(const char *nws, bool daytime)
  {
    updateWeather(
      nwsWeatherTypeLookup(nws, (daytime) ?
        DAY_TIME : NIGHT_TIME)
    );
  }

  // Lookup our icon filename from our
  // weather type and load the icon. This is
  // called upon receipt of a weather state
  // MQTT message.
  void updateWeather(weatherType newWeather)
  {
    // Update our widget icon
    if (newWeather == WEATHER_UNKNOWN) {
      _warn("weather condition reported as unknown, using "
          "previous condition");
      return;
    }

    weather = newWeather;
    // The snow icons contain static precipitation; use their cloud-only counterpart.
    const bool animatedSnow = weather == WEATHER_SNOWY ||
        weather == WEATHER_SNOWY_RAINY || weather == WEATHER_RAINY_SNOWY;
    updateIcon(animatedSnow ? ICON_WEATHER_RAINY : weatherIconLookup(weather));

    // Make a copy of our icon image
    // Used in animation as a "background layer" reference
    if (iImageOrig)
      delete[] iImageOrig;

    auto size = iWidth * iHeight * 3;
    iImageOrig = new uint8_t[size];
    previousFrame.resize(size);

    if (!iImageOrig) {
      _error(__METHOD_ARG__(weatherStr(weather)));
      _error("  unable to allocate buffer for icon "\
          "image, aborting!");
      return;
    }

    // Copy the data
    memcpy((void *)iImageOrig, iImage, size);

    // iImage/iWidth set in DashboardWidget::updateIcon() above
    aConf = {
        (uint8_t *)iImage, iImageOrig, iWidth, iHeight, weather
    };

    // Find our animation and if present, configure
    if (auto anim = getAnimation(weather))
    {
      anim->config(aConf);
      firstAnimationFrame = true;
      setImageUpdatePeriod(
          anim->getUpdatePeriod()
      );
      _debug("animationPeriod: %ld ms",
        anim->getUpdatePeriod().count());
      anim->setInit(true);
    }
    else {
      _warn(__METHOD_ARG__(weatherStr(weather)));
      _warn("  animation not set for weather condition, "
          "skipping configuration");
    }
  }

  // Generate a new animation frame
  // and render to the display
  void doImageUpdate()
  {
    // This will likely be called without init
    // for a brief time upon startup. Animation config
    // update is only triggered after a weather state
    // MQTT message

    // TODO: Check to see if animation is actually active/
    // visible (eg: background weather forecast widget)
    auto anim = getAnimation(weather);
    if (!active || !anim || !anim->isInit())
        return;

    const auto now = steady_clock::now();
    if (now - lastRenderTime < minimumRenderInterval)
      return;
    lastRenderTime = now;

    const auto size = aConf.imgWidth * aConf.imgHeight * 3;
    memcpy(previousFrame.data(), aConf.image, size);
    memcpy((void *)aConf.image, aConf.origImage, size);
    anim->updateAnimation();
    if (firstAnimationFrame) {
      // Configuration may have changed pixels before the first frame.
      renderIcon();
      firstAnimationFrame = false;
    } else {
      renderIconChanges(previousFrame.data(), aConf.origImage);
    }
  }
};

#endif