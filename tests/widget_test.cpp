#include "widget.h"

#include <led-matrix.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <unistd.h>

uint8_t brightness = 25;
uint8_t boldBrightnessIncrease = 100;
uint32_t cycle = 0;
Color colorBlack(0, 0, 0);
Color colorDarkGrey(16, 16, 16);
Color colorText(128, 128, 128);
rgb_matrix::RGBMatrix *matrix = nullptr;

struct DrawnGlyph {
  char glyph;
  int x, y;
};
std::vector<DrawnGlyph> drawnGlyphs;

struct DrawnIcon {
  int x, y, width, height;
  std::array<uint8_t, 3> color;
};
std::vector<DrawnIcon> drawnIcons;
unsigned clearedRects = 0;

namespace rgb_matrix {
Font::Font() {}
Font::~Font() {}
bool Font::LoadFont(const char *) { return true; }
int DrawText(Canvas *, const Font &, int x, int y, const Color &,
    const Color *, const char *text, int)
{
  const int start = x;
  for (; *text; ++text, x += 6)
    drawnGlyphs.push_back({*text, x, y});
  return x - start;
}
}

void drawRect(uint16_t, uint16_t, uint16_t, uint16_t, Color) { ++clearedRects; }
void drawIcon(int x, int y, int width, int height, const uint8_t *image) {
  drawnIcons.push_back({x, y, width, height, {image[0], image[1], image[2]}});
}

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
  void configureText(GirderFont *font, uint8_t textWidth, bool variable, textAlignType align) {
    setBounds(textWidth, 16);
    setOrigin(20, 2);
    setCustomTextConfig(textWidth, 0, colorText, align, font);
    setVariableWidth(variable);
    tAlertLevel = 0;
    customTextRender = nullptr;
  }
  void assignText(std::string text) { setText(text.data()); }
  void drawTextNow() { renderText(); }
  void drawIconChanges(const uint8_t *previous, const uint8_t *background) {
    renderIconChanges(previous, background);
  }
  unsigned visibleLimit() const { return tVisibleSize; }
};

void testAnimatedIconUpdates()
{
  TestWidget widget;
  widget.setOrigin(20, 2);
  widget.setIconOrigin(3, 4);
  const std::array<uint8_t, 18> background{
      40,40,40, 0,0,0, 0,0,0,
      0,0,0, 60,60,60, 40,40,40
  };
  const std::array<uint8_t, 18> previous{
      40,40,40, 0,0,0, 10,20,30,
      70,80,90, 50,50,50, 40,40,40
  };
  const std::array<uint8_t, 18> current{
      40,40,40, 10,20,30, 0,0,0,
      70,80,90, 60,60,60, 40,40,40
  };
  widget.setIconImage(3, 2, current.data());
  drawnIcons.clear();
  clearedRects = 0;
  drawnGlyphs.clear();
  widget.drawIconChanges(previous.data(), background.data());

  assert(clearedRects == 0 && drawnGlyphs.empty());
  assert(drawnIcons.size() == 4);
  assert(drawnIcons[0].x == 24 && drawnIcons[0].y == 6);
  assert((drawnIcons[0].color == std::array<uint8_t, 3>{10,20,30}));
  assert(drawnIcons[1].x == 25 && drawnIcons[1].y == 6);
  assert((drawnIcons[1].color == std::array<uint8_t, 3>{0,0,0}));
  assert(drawnIcons[2].x == 23 && drawnIcons[2].y == 7);
  assert((drawnIcons[2].color == std::array<uint8_t, 3>{70,80,90}));
  assert(drawnIcons[3].x == 24 && drawnIcons[3].y == 7);
  assert((drawnIcons[3].color == std::array<uint8_t, 3>{60,60,60}));
  for (const auto& icon : drawnIcons)
    assert(icon.width == 1 && icon.height == 1);

  drawnIcons.clear();
  widget.setActive(false);
  widget.drawIconChanges(previous.data(), background.data());
  assert(drawnIcons.empty());
}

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

std::string renderedText()
{
  std::string text;
  for (const auto& glyph : drawnGlyphs)
    text += glyph.glyph;
  return text;
}

void testVisibleTextLimit()
{
  GirderFont font(GirderFont::FONT_DEFAULT);
  std::unique_ptr<rgb_matrix::Font> fontStorage(font.font);
  TestWidget widget;
  widget.configureText(&font, 60, true, DashboardWidget::ALIGN_LEFT);
  widget.setVisibleTextLength(5);
  for (size_t length : {0, 4, 5, 6}) {
    const std::string text(length, 'A');
    widget.assignText(text);
    drawnGlyphs.clear();
    widget.drawTextNow();
    assert(renderedText() == text.substr(0, 5));
    assert(widget.getText() == text);
  }

  widget.setVisibleTextLength(0);
  widget.assignText("AAAA");
  drawnGlyphs.clear();
  widget.drawTextNow();
  assert(drawnGlyphs.empty());
  widget.setVisibleTextLength(WIDGET_TEXT_LEN);
  assert(widget.visibleLimit() == WIDGET_TEXT_LEN);
  widget.setVisibleTextLength(65535);
  assert(widget.visibleLimit() == WIDGET_TEXT_LEN);
  const std::string fullText(WIDGET_TEXT_LEN, 'A');
  widget.assignText(fullText);
  drawnGlyphs.clear();
  widget.drawTextNow();
  assert(!drawnGlyphs.empty());
  assert(widget.getText() == fullText);
  assert(widget.getText()[WIDGET_TEXT_LEN] == '\0');
}

void testWidgetTextBounds()
{
  GirderFont font(GirderFont::FONT_DEFAULT);
  std::unique_ptr<rgb_matrix::Font> fontStorage(font.font);
  for (bool variable : {false, true}) {
    for (auto align : {DashboardWidget::ALIGN_LEFT, DashboardWidget::ALIGN_CENTER,
        DashboardWidget::ALIGN_RIGHT}) {
      TestWidget widget;
      widget.configureText(&font, 20, variable, align);
      widget.setVisibleTextLength(20);
      widget.assignText(std::string(20, 'A'));
      drawnGlyphs.clear();
      widget.drawTextNow();
      assert(!drawnGlyphs.empty());
      for (const auto& glyph : drawnGlyphs) {
        assert(glyph.x >= 20);
        assert(glyph.x + 6 <= 40);
      }
    }
  }
}

void testTextCoordinateRange()
{
  GirderFont font(GirderFont::FONT_DEFAULT);
  std::unique_ptr<rgb_matrix::Font> fontStorage(font.font);
  assert(textRenderLength("", &font) == 0);
  const std::string text(WIDGET_TEXT_LEN, 'A');
  drawnGlyphs.clear();
  drawText(250, 250, colorText, text.c_str(), &font, true);
  assert(drawnGlyphs.size() == WIDGET_TEXT_LEN);
  for (size_t index = 0; index < drawnGlyphs.size(); ++index) {
    assert(drawnGlyphs[index].x == 250 + int(index * 6));
    assert(drawnGlyphs[index].y == 258);
  }
}

void customTextRenderer TEXT_RENDER_SIG
{
  drawText(x, y, color, text, font, vWidth);
}

void testCustomAndNarrowText()
{
  GirderFont font(GirderFont::FONT_DEFAULT);
  std::unique_ptr<rgb_matrix::Font> fontStorage(font.font);
  TestWidget widget;
  widget.configureText(&font, 20, true, DashboardWidget::ALIGN_LEFT);
  widget.setOrigin(250, 1);
  widget.setVisibleTextLength(2);
  widget.setCustomTextRender(customTextRenderer);
  widget.assignText("AAAA");
  drawnGlyphs.clear();
  widget.drawTextNow();
  assert(renderedText() == "AA");
  assert(drawnGlyphs.front().x == 256);
  for (const auto& glyph : drawnGlyphs)
    assert(glyph.x + 6 <= 270);

  for (uint8_t width : {0, 5}) {
    widget.configureText(&font, width, true, DashboardWidget::ALIGN_RIGHT);
    drawnGlyphs.clear();
    widget.drawTextNow();
    assert(drawnGlyphs.empty());
  }
  assert(textFitLength(".", &font, true, 1) == 1);
  assert(textFitLength("AA", &font, true, 11) == 1);
  assert(textFitLength("AA", &font, true, 12) == 2);

  GirderFont large(GirderFont::FONT_LARGE);
  std::unique_ptr<rgb_matrix::Font> largeStorage(large.font);
  assert(textFitLength(".", &large, true, 1) == 0);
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
  testAnimatedIconUpdates();
  testPolymorphicDestruction();
  testVisibleTextLimit();
  testWidgetTextBounds();
  testTextCoordinateRange();
  testCustomAndNarrowText();

  std::filesystem::current_path(originalPath);
  std::filesystem::remove_all(sandbox);
  std::cout << "Widget checks passed: PNG validation, update ownership, and bounded text layout.\n";
}