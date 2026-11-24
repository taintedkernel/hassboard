#include <stdint.h>

#include "matrix.h"
#include "logger.h"


#define COLOR_DEFAULT_R 16
#define COLOR_DEFAULT_G 16
#define COLOR_DEFAULT_B 16

extern Matrix *matrix;

BEGIN_EVENT_TABLE(Matrix, wxPanel)
EVT_PAINT(Matrix::PaintEvent)
END_EVENT_TABLE()

// These functions perform a conversion
//
// The original hardware implementation is
// a low-resolution pixel grid.
//
// The simulation is a rendering of this
// low-res grid onto a high-resolution
// GUI implementation. Each pixel is
// represented by a square.
//
// Given this change, the square requires
// and top-left & bottom-right set of (x,y)
// coordinates, as opposed to a single (x,y)
// coordinate pair.
uint16_t M2PxL(uint16_t x) {
  return (x * SIM_PIXEL_TOTAL);
}
uint16_t M2PxR(uint16_t x) {
  return (x * (SIM_PIXEL_TOTAL + 1)) - 1;
}
uint16_t M2PyT(uint16_t y) {
  return M2PxL(y);
}
uint16_t M2PyB(uint16_t y) {
  return M2PxR(y);
}
Pixel Matrix2Pixel(uint16_t x, uint16_t y) {
  return Pixel(M2PxL(x), M2PyT(y), M2PxR(x), M2PyB(y));
}


Matrix::Matrix(wxFrame *parent) : wxPanel(parent),
    cache(width, height, SIM_PIXEL_SIZE, [](Color color, int pixelSize) {
      wxBitmap tile(pixelSize, pixelSize);
      {
        wxMemoryDC dc(tile);
        dc.SetBackground(*wxBLACK_BRUSH);
        dc.Clear();
        dc.SetPen(*wxBLACK_PEN);
        dc.SetBrush(wxBrush(wxColor(color.r, color.g, color.b)));
        dc.DrawRectangle(0, 0, pixelSize - 1, pixelSize - 1);
      }
      const auto image = tile.ConvertToImage();
      return std::vector<uint8_t>(image.GetData(),
          image.GetData() + pixelSize * pixelSize * 3);
    })
{
  SetBackgroundStyle(wxBG_STYLE_PAINT);
}

void Matrix::SetUpdated() { cache.SetUpdated(); }
void Matrix::ClearUpdated() { cache.ClearUpdated(); }
bool Matrix::IsUpdated() { return cache.IsUpdated(); }

void Matrix::Clear()
{
  cache.Clear();
}

void Matrix::Fill(uint8_t red, uint8_t green, uint8_t blue) {
  SetUpdated();
}

void Matrix::SetPixel(int x, int y,
    uint8_t red, uint8_t green, uint8_t blue)
{
  x++;
  y += 2;

  if (x < 0 || x >= width) return;
  if (y < 0 || y >= height) return;

  if (red == 0 && green == 0 && blue == 0) {
    red = COLOR_DEFAULT_R;
    green = COLOR_DEFAULT_G;
    blue = COLOR_DEFAULT_B;
  }
  // if (red != COLOR_DEFAULT_R &&
  //     green != COLOR_DEFAULT_G &&
  //     blue != COLOR_DEFAULT_B)
  // {
  //     _debug("SetPixel(%d,%d) = (%d,%d,%d)", x, y, red, green, blue);
  // }

  cache.SetPixel(x, y, Color(red, green, blue));
}

rgb_matrix::Color* Matrix::GetPixel(int x, int y)
{
  return cache.GetPixel(x, y);
}

void Matrix::PaintEvent(wxPaintEvent& evt)
{
  PaintNow();
}

void Matrix::PaintNow()
{
  wxPaintDC dc(this);
  Render(dc);
}

wxRect Matrix::UpdateCachedBitmap()
{
  const auto damage = cache.Update();
  wxRect rectangle(damage.x, damage.y, damage.width, damage.height);
  wxImage image(cache.RasterWidth(), cache.RasterHeight(), cache.Data(), true);
  if (!cachedBitmap.IsOk()) {
    cachedBitmap = wxBitmap(image);
    return wxRect(0, 0, cache.RasterWidth(), cache.RasterHeight());
  }
  if (!rectangle.IsEmpty()) {
    wxBitmap patch(image.GetSubImage(rectangle));
    wxMemoryDC bitmapDC(cachedBitmap);
    bitmapDC.DrawBitmap(patch, rectangle.x, rectangle.y, false);
  }
  return rectangle;
}

void Matrix::RefreshUpdated()
{
  if (!IsUpdated())
    return;
  const auto damage = UpdateCachedBitmap();
  if (!damage.IsEmpty())
    RefreshRect(damage, false);
}

void Matrix::Render(wxDC& dc)
{
  if (!cachedBitmap.IsOk())
    UpdateCachedBitmap();
  dc.DrawBitmap(cachedBitmap, 0, 0, false);

  const auto size = GetClientSize();
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(*wxBLACK_BRUSH);
  if (size.x > cache.RasterWidth())
    dc.DrawRectangle(cache.RasterWidth(), 0, size.x - cache.RasterWidth(), size.y);
  if (size.y > cache.RasterHeight())
    dc.DrawRectangle(0, cache.RasterHeight(), std::min(size.x, cache.RasterWidth()),
        size.y - cache.RasterHeight());
}

void Matrix::DrawSquare(wxDC& dc, int mx, int my)
{
  auto color = GetPixel(mx, my);
  if (!color) return;

  dc.SetBrush(wxBrush(wxColor(color->r, color->g, color->b)));
  dc.DrawRectangle(M2PxL(mx), M2PyT(my),
      SIM_PIXEL_SIZE - 1, SIM_PIXEL_SIZE - 1);
}


// The following functions are taken from the rpi-rgb-led-matrix library
template <typename byte_iterator>
uint32_t utf8_next_codepoint(byte_iterator &it) {
  uint32_t cp = *it++;
  if (cp < 0x80) {
    return cp;   // iterator already incremented.
  }
  else if ((cp & 0xE0) == 0xC0) {
    cp = ((cp & 0x1F) << 6) + (*it & 0x3F);
  }
  else if ((cp & 0xF0) == 0xE0) {
    cp = ((cp & 0x0F) << 12) + ((*it & 0x3F) << 6);
    cp += (*++it & 0x3F);
  }
  else if ((cp & 0xF8) == 0xF0) {
    cp = ((cp & 0x07) << 18) + ((*it & 0x3F) << 12);
    cp += (*++it & 0x3F) << 6;
    cp += (*++it & 0x3F);
  }
  else if ((cp & 0xFC) == 0xF8) {
    cp = ((cp & 0x03) << 24) + ((*it & 0x3F) << 18);
    cp += (*++it & 0x3F) << 12;
    cp += (*++it & 0x3F) << 6;
    cp += (*++it & 0x3F);
  }
  else if ((cp & 0xFE) == 0xFC) {
    cp = ((cp & 0x01) << 30) + ((*it & 0x3F) << 24);
    cp += (*++it & 0x3F) << 18;
    cp += (*++it & 0x3F) << 12;
    cp += (*++it & 0x3F) << 6;
    cp += (*++it & 0x3F);
  }
  ++it;
  return cp;
}

bool SetImage(int canvas_offset_x, int canvas_offset_y,
    const uint8_t *buffer, size_t size,
    int width, int height, bool is_bgr)
{
  if (3 * width * height != (int)size)   // Sanity check
  return false;

  int image_display_w = width;
  int image_display_h = height;

  size_t skip_start_row = 0;   // Bytes to skip before each row
  if (canvas_offset_x < 0) {
    skip_start_row = -canvas_offset_x * 3;
    image_display_w += canvas_offset_x;
    if (image_display_w <= 0) return false;  // Done. outside canvas.
    canvas_offset_x = 0;
  }
  if (canvas_offset_y < 0) {
    // Skip buffer to the first row we'll be showing
    buffer += 3 * width * -canvas_offset_y;
    image_display_h += canvas_offset_y;
    if (image_display_h <= 0) return false;  // Done. outside canvas.
    canvas_offset_y = 0;
  }
  const int w = std::min((int)matrix->width, canvas_offset_x + image_display_w);
  const int h = std::min((int)matrix->height, canvas_offset_y + image_display_h);

  // Bytes to skip for wider than canvas image at the end of a row
  const size_t skip_end_row = (canvas_offset_x + image_display_w > w)
    ? (canvas_offset_x + image_display_w - w) * 3
    : 0;

  // Let's make this a combined skip per row and ajust where we start.
  const size_t next_row_skip = skip_start_row + skip_end_row;
  buffer += skip_start_row;

  if (is_bgr) {
    for (int y = canvas_offset_y; y < h; ++y) {
      for (int x = canvas_offset_x; x < w; ++x) {
        matrix->SetPixel(x, y, buffer[2], buffer[1], buffer[0]);
        buffer += 3;
      }
      buffer += next_row_skip;
    }
  } else {
    for (int y = canvas_offset_y; y < h; ++y) {
      for (int x = canvas_offset_x; x < w; ++x) {
        matrix->SetPixel(x, y, buffer[0], buffer[1], buffer[2]);
        buffer += 3;
      }
      buffer += next_row_skip;
    }
  }
  return true;
}

int DrawText(const rgb_matrix::Font &font, int x, int y,
    const Color &color, const Color *background_color,
    const char *utf8_text, int kerning_offset)
{
  const int start_x = x;
  while (*utf8_text) {
    const uint32_t cp = utf8_next_codepoint(utf8_text);
    x += font.DrawGlyph(x, y, color, background_color, cp);
    x += kerning_offset;
  }
  return x - start_x;
}
