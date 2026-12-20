#ifndef ANIMATEDWIDGET_H
#define ANIMATEDWIDGET_H

#include "dynamicwidget.h"
#include "datetime.h"
#include "weather.h"
#include "logger.h"

#include <png++/png.hpp>
#include <sys/stat.h>
#include <string.h>
#include <time.h>

#include <random>
#include <memory>
#include <string>
#include <ranges>
#include <tuple>
#include <functional>
#include <utility>

using rgb_matrix::Color;
using std::vector;
using std::string;

typedef std::uniform_int_distribution<> distrib;


// Calculate offset into an RGB 8-bit raw image buffer
uint16_t imgIndex(uint8_t x, uint8_t y, uint8_t width) {
  return 3 * (y * width + x);
}

rgb_matrix::Color getRandomColor(weatherType weather)
{
  static std::mt19937 gen(std::random_device{}());
  static std::map<weatherType, vector<Color>> palettes;

  auto [palette, inserted] = palettes.try_emplace(weather);
  if (inserted) {
    for (const auto& hexColor : weatherColors(weather)) {
      auto color = std::stoul(hexColor, nullptr, 16);
      palette->second.emplace_back(
          (color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff);
    }
  }

  const auto& colors = palette->second;
  if (colors.empty())
    return Color();

  std::uniform_int_distribution<size_t> colorIndex(0, colors.size() - 1);
  return colors[colorIndex(gen)];
}

/*
 weather conditions/types:
 - sunny, cloudy, rainy, snowy, etc

 animation types:
 - drop animation:
   - rain, snow
 - sun/ray animation: (idea)
   - sunny
 - wind animation: (idea)
   - windy
 - other animations?
*/

// Data structure to store coordinates
// for a rendering bounding rectangle
struct Bounds {
  uint8_t xTop, yTop;
  uint8_t xBot, yBot;
  Bounds() : xTop(0), yTop(0), xBot(0), yBot(0) {}
  Bounds(uint8_t xT, uint8_t yT, uint8_t xB, uint8_t yB) :
    xTop(xT), yTop(yT), xBot(xB), yBot(yB) {}
};

// Class to store configuration for an animation:
//   - Image parameters/buffers
//   - Animation bounds
//   - Weather type
class AnimatedConfig
{
public:
  uint8_t *image;
  const uint8_t *origImage;
  uint8_t imgWidth;
  uint8_t imgHeight;
  Bounds bounds;
  weatherType weather;

  int8_t (*pixelGenX)(int8_t);
  int8_t (*pixelGenY)(int8_t);

  AnimatedConfig() {};
  AnimatedConfig(uint8_t *i, const uint8_t *o,
    uint8_t w, uint8_t h, weatherType wthr) : image(i), origImage(o),
    imgWidth(w), imgHeight(h), weather(wthr) {};

  void setBounds(const Bounds &b) { bounds = b; }
  void setPixelGen(int8_t (*x)(int8_t), int8_t (*y)(int8_t)) {
    pixelGenX = x;
    pixelGenY = y;
  }

  // Return bounds as a tuple for readability
  std::tuple<uint8_t, uint8_t, uint8_t, uint8_t> getBounds()
  {
    return std::make_tuple(
      bounds.xTop, bounds.yTop,
      bounds.xBot, bounds.yBot
    );
  }
};

// Simple data structure to store information
// about a pixel used in animations.  Built-in
// bounds checking and rendering to image buffer.
struct Pixel {
  uint8_t x, y;
  uint8_t num;
  Color c;
  Pixel() : x(0), y(0), num(0), c(Color(0,0,0)) {}
  Pixel(uint8_t x, uint8_t y, uint8_t n, Color c) :
    x(x), y(y), num(n), c(c) {}
  bool checkBounds(const Bounds &b) {
    return (checkXBounds(b) && checkYBounds(b));
  }
  bool checkYBounds(const Bounds &b) {
    return (y >= b.yTop && y <= b.yBot);
  }
  bool checkXBounds(const Bounds &b) {
    return (x >= b.xTop && x <= b.xBot);
  }
  inline uint16_t index(const uint8_t& width) {
    return 3 * (y * width + x);
  }
  void render(uint8_t *image, const uint8_t& width) {
    auto idx = index(width);
    image[idx]   = c.r;
    image[idx+1] = c.g;
    image[idx+2] = c.b;
  }
};

//
// [===--- GenericDrop ---===]
//
// A class to handle "drop" (eg: precip) logic
//
// Assumptions: Drops move (straight) down, pixels
// that fall outside our bounds are removed.
//
class GenericDrop : public AnimatedConfig
{
private:
  uint8_t x, y, id;
  uint8_t moveEvery, moveFrame = 0;
  vector<Pixel> pixels;

public:
  GenericDrop(uint8_t id, const AnimatedConfig& conf, uint8_t moveEvery = 1) :
      AnimatedConfig(conf), id(id), moveEvery(moveEvery) {}

  auto size() {
    return pixels.size();
  }

  // Build a stacked set of several pixels,
  // starting at our drop origin and growing up
  void init(uint8_t iX, uint8_t iY, uint8_t pixelCount)
  {
    // Set our base coordinates
    x = iX; y = iY;
    pixels.reserve(pixelCount);

    // Sample random colors from our color list to use
    for (auto i = 0; i < pixelCount; i++)
    {
      // _debug("%s: pixel %d, y: %d", __METHOD__, i, pixelGenY(i));
      pixels.push_back(
        Pixel(
          x + pixelGenX(i),
          y + pixelGenY(i),
          i, getRandomColor(weather)
        )
      );
    }

    render();
  }

  // Render a drop's pixels, if inside our bounds
  void render() {
    for (vector<Pixel>::iterator pxl = pixels.begin();
      pxl != pixels.end(); pxl++) {
        if (pxl->checkBounds(bounds))
          pxl->render(image, imgWidth);
    }
  }

  // Shift all pixels down a row, removing ones
  // outside of our bounds
  void move()
  {
    if (++moveFrame < moveEvery) {
      render();
      return;
    }
    moveFrame = 0;

    vector<Pixel>::iterator pxl;

    // Clear pixels (copy data from original image)
    for (pxl = pixels.begin(); pxl != pixels.end(); pxl++)
    {
      auto index = pxl->index(imgWidth);
      memcpy(image+index, origImage+index, sizeof(uint8_t)*3);
    }

    // Check bounds, move and render at new location
    for (pxl = pixels.begin(); pxl != pixels.end();)
    {
      // Remove the pixel if it lies outside our bounds
      if (pxl->y >= bounds.yBot) {
        pxl = pixels.erase(pxl);
        continue;
      }

      // Update the position, then set the pixel color
      // in the new location
      pxl->y += 1;

      if (pxl->checkBounds(bounds)) {
        pxl->render(image, imgWidth);
      }

      pxl++;
    }
  }
};


//
// [===--- DropAnimation ---===]
//
// Class used to handle animation of drops (eg: precipitation)
//
// Some assumptions here: A cloud graphic exists directly
// above the configured bounds. Drops are of size [2,3] pixels.
// New drops are created to replace those that scroll/move
// outside the defined bounds.
//
class DropAnimation
{
private:
  bool init = false;
  vector<GenericDrop> drops;

protected:
  uint8_t dropId = 0;
  AnimatedConfig conf;

public:
  virtual GenericDrop* makeDrop(bool) { return NULL; }
  auto dropCount() { return drops.size(); }

  // Initialize our drop animation with a provided config
  void configDrop(const AnimatedConfig& animConf)
  {
    conf = animConf;
    drops.clear();
    init = true;
  }

  // Create a drop at a random location within our bounds //
  //
  // TODO: Add some logic to prevent "clustering" (eg: ensure
  // semi-uniform distribution, maybe with a mandatory spacing)
  void addDrop(bool inCloud = true)
  {
    if (!init) {
      _error(__METHOD__);
      _error("  called without initialization, aborting!");
      return;
    }

    std::unique_ptr<GenericDrop> drop(makeDrop(inCloud));
    if (drop)
      drops.push_back(std::move(*drop));
  }

  // Update our drop animation //
  //
  // Move all of the drops them, removing any which scrolled
  // out of our window and add new ones to replace
  void updateDropAnimation()
  {
    if (!init) {
      _error(__METHOD__);
      _error("  called without initialization, aborting!");
      return;
    }

    // Iterate through our drops
    uint8_t removedDrops = 0;
    for (vector<GenericDrop>::iterator drop = drops.begin();
      drop != drops.end();)
    {
      // Move the drop, removing pixels that lie outside our bounds
      drop->move();

      // If no pixels are left in our drop, then remove it
      if (drop->size() == 0) {
        drop = drops.erase(drop);
        removedDrops++;
      }
      else drop++;
    }

    for (auto i=0; i<removedDrops; i++, addDrop());
  }
};

//
// [===--- AnimationBase ---===]
//
// Base class used to handle animation
//
// Mainly consists of initialization, timing
// and configuration virtual base methods to be
// implemented in child classes
class AnimationBase {
private:
  bool aInit = false;

public:
  const uint16_t DEFAULT_INTERVAL_MS = 100;
  bool isInit() { return aInit; }
  void setInit(bool init) { aInit = init; }

  //
  // Functions overridden in our derived classes
  // Defines the interface between WeatherWidget
  // and the animations
  //

  // Set any animation configuration parameters
  virtual void config(AnimatedConfig& animConf) {}

  // Provide update interval to weather widget
  virtual milliseconds getUpdatePeriod() {
    return milliseconds(DEFAULT_INTERVAL_MS);
  }

  // Render next animation frame
  virtual void updateAnimation() {}
};

#endif