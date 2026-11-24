#include "widget.h"

#include <led-matrix.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unistd.h>

uint8_t brightness = 25;
uint8_t boldBrightnessIncrease = 100;
uint32_t cycle = 0;
Color colorBlack(0, 0, 0);
Color colorDarkGrey(16, 16, 16);
Color colorText(128, 128, 128);
GirderFont *defaultFont = nullptr;
rgb_matrix::RGBMatrix *matrix = nullptr;

void drawRect(uint16_t, uint16_t, uint16_t, uint16_t, Color) {}
void drawIcon(int, int, int, int, const uint8_t *) {}
void drawText(uint8_t, uint8_t, Color, const char *, GirderFont *, bool, bool) {}
uint16_t textRenderLength(const char *, GirderFont *) { return 0; }

class TestWidget : public DashboardWidget
{
  std::array<uint8_t, 12> original{};

public:
  TestWidget() : DashboardWidget("png-test") {
    tData[0] = '\0';
    setIconImage(2, 2, original.data());
  }

  const uint8_t *image() const { return iImage; }
  uint8_t imageWidth() const { return iWidth; }
  uint8_t imageHeight() const { return iHeight; }
  void restoreOriginal() { setIconImage(2, 2, original.data()); }
};

void writePng(const char *filename, size_t width, size_t height)
{
  png::image<png::rgb_pixel> image(width, height);
  for (size_t row = 0; row < height; ++row)
    for (size_t column = 0; column < width; ++column)
      image.set_pixel(column, row, png::rgb_pixel(10 + column, 20 + row, 30));
  image.write(filename);
}

void testExactSize()
{
  writePng("exact.png", 2, 2);
  TestWidget widget;
  const auto *previous = widget.image();
  widget.setIconImage(2, 2, "exact.png");
  assert(widget.image() != previous);
  assert(widget.imageWidth() == 2 && widget.imageHeight() == 2);
  const std::array<uint8_t, 12> expected{10, 20, 30, 11, 20, 30,
      10, 21, 30, 11, 21, 30};
  assert(std::equal(expected.begin(), expected.end(), widget.image()));
}

void testRejectedDimensions()
{
  const std::array<std::array<size_t, 2>, 7> dimensions{{
      {3, 3}, {1, 1}, {3, 1}, {1, 3}, {2, 3}, {3, 2}, {255, 255}
  }};
  TestWidget widget;
  widget.setIconImage(2, 2, "exact.png");
  const auto *previous = widget.image();
  const std::array<uint8_t, 12> saved{10, 20, 30, 11, 20, 30,
      10, 21, 30, 11, 21, 30};
  for (const auto& size : dimensions) {
    writePng("mismatch.png", size[0], size[1]);
    widget.setIconImage(2, 2, "mismatch.png");
    assert(widget.image() == previous);
    assert(widget.imageWidth() == 2 && widget.imageHeight() == 2);
    assert(std::equal(saved.begin(), saved.end(), widget.image()));
  }
}

void testLargeExactSize()
{
  writePng("large.png", 255, 255);
  TestWidget widget;
  widget.setIconImage(255, 255, "large.png");
  assert(widget.imageWidth() == 255 && widget.imageHeight() == 255);
  for (size_t row = 0; row < 255; ++row) {
    for (size_t column = 0; column < 255; ++column) {
      const auto offset = 3 * (row * 255 + column);
      assert(widget.image()[offset] == uint8_t(10 + column));
      assert(widget.image()[offset + 1] == uint8_t(20 + row));
      assert(widget.image()[offset + 2] == 30);
    }
  }
}

void testUnreadableImages()
{
  TestWidget widget;
  widget.setIconImage(2, 2, "exact.png");
  const auto *previous = widget.image();
  widget.setIconImage(2, 2, "missing.png");
  assert(widget.image() == previous);

  {
    std::ofstream malformed("malformed.png");
    malformed << "not a PNG";
  }
  widget.setIconImage(2, 2, "malformed.png");
  assert(widget.image() == previous);
  assert(widget.imageWidth() == 2 && widget.imageHeight() == 2);
}

void testFallbackImages()
{
  std::filesystem::create_directory("icons");
  writePng("icons/clouds_unknown-1.0.png", 2, 2);
  {
    TestWidget widget;
    const auto *previous = widget.image();
    widget.setIconImage(2, 2, "missing.png");
    assert(widget.image() != previous);
    assert(widget.imageWidth() == 2 && widget.imageHeight() == 2);
    assert(widget.image()[0] == 10 && widget.image()[1] == 20);
  }

  writePng("icons/clouds_unknown-1.0.png", 3, 3);
  TestWidget widget;
  const auto *previous = widget.image();
  widget.setIconImage(2, 2, "missing.png");
  assert(widget.image() == previous);
  assert(widget.imageWidth() == 2 && widget.imageHeight() == 2);
}

void testNumericUpdates()
{
  TestWidget widget;
  widget.setActive(false);
  char temperature[] = "21.8";
  char fractional[] = "1.25";

  for (unsigned update = 0; update < 1000; ++update)
    widget.updateText(temperature, tempIntHelper, false);
  assert(strcmp(widget.getText(), "21") == 0);

  for (unsigned update = 0; update < 1000; ++update)
    widget.updateText(temperature, tempC2FHelper, false);
  const char fahrenheit[] = {'7', '1', char(176), '\0'};
  assert(strcmp(widget.getText(), fahrenheit) == 0);

  for (unsigned update = 0; update < 1000; ++update)
    widget.updateText(fractional, floatStrLen, false);
  assert(strcmp(widget.getText(), "1.2") == 0);
}

void testIconReplacement()
{
  const std::array<uint16_t, 4> packed{0xf800, 0x07e0, 0x001f, 0xffff};
  TestWidget widget;
  for (unsigned update = 0; update < 1000; ++update) {
    widget.setIconImage(2, 2, "exact.png");
    assert(widget.image()[0] == 10 && widget.image()[1] == 20);
    widget.setIconImage(2, 2, widget.image());
    assert(widget.image()[0] == 10 && widget.image()[1] == 20);
    widget.setIconImage(2, 2, "exact.png");
    widget.setIconImage(2, 2, packed.data());
    assert(widget.image()[0] == 248 && widget.image()[1] == 0);
    widget.setIconImage(2, 2, packed.data());
    widget.restoreOriginal();
    widget.setIconImage(2, 2, "exact.png");
    widget.restoreOriginal();
  }
}

void testPolymorphicDestruction()
{
  std::unique_ptr<DashboardWidget> widget = std::make_unique<TestWidget>();
  widget->setIconImage(2, 2, "exact.png");
}

int main()
{
  const auto originalPath = std::filesystem::current_path();
  const auto sandbox = std::filesystem::temp_directory_path() /
      ("smartgirder-widget-test-" + std::to_string(getpid()));
  std::filesystem::create_directories(sandbox);
  std::filesystem::current_path(sandbox);

  testExactSize();
  testRejectedDimensions();
  testLargeExactSize();
  testUnreadableImages();
  testFallbackImages();
  testNumericUpdates();
  testIconReplacement();
  testPolymorphicDestruction();

  std::filesystem::current_path(originalPath);
  std::filesystem::remove_all(sandbox);
  std::cout << "Widget checks passed: PNG validation, numeric updates, and loaded/static icon replacement.\n";
}