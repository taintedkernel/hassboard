#ifndef MATRIX_H
#define MATRIX_H

#include <stddef.h>

#include <wx/wx.h>
#include <wx/dcbuffer.h>

#include "graphics.h"

#include "display.h"
#include "matrixcache.h"

using rgb_matrix::Color;

struct Pixel {
    Pixel() : xLeft(0), yTop(0), xRight(0), yBottom(0) {}
    Pixel(uint16_t xL, uint16_t yT, uint16_t xR, uint16_t yB) :
        xLeft(xL), yTop(yT), xRight(xR), yBottom(yB) {}
    uint16_t xLeft, yTop, xRight, yBottom;
};

uint16_t M2PxL(uint16_t);
uint16_t M2PyT(uint16_t);
uint16_t M2PxR(uint16_t);
uint16_t M2PyB(uint16_t);

Pixel Matrix2Pixel(uint16_t, uint16_t);

class Matrix : public wxPanel
{
public:
    Matrix(wxFrame *parent);

    const uint16_t width = DISPLAY_WIDTH;
    const uint16_t height = DISPLAY_HEIGHT;

// void start();
    void Clear();
    void Fill(uint8_t red, uint8_t green, uint8_t blue);
    void SetPixel(int x, int y,
        uint8_t red, uint8_t green, uint8_t blue);
    Color* GetPixel(int x, int y);

    void PaintEvent(wxPaintEvent& evt);
    void PaintNow();
    void RefreshUpdated();
    void Render(wxDC& dc);
    void DrawSquare(wxDC& dc, int mx, int my);
    void SetUpdated();
    void ClearUpdated();
    bool IsUpdated();

    DECLARE_EVENT_TABLE()

private:
    MatrixCache cache;
    wxBitmap cachedBitmap;
    wxRect UpdateCachedBitmap();
};

bool SetImage(int canvas_offset_x, int canvas_offset_y,
    const uint8_t *image_buffer, size_t buffer_size_bytes,
    int image_width, int image_height, bool is_bgr);
int DrawText(const rgb_matrix::Font &font, int x, int y,
    const Color &color, const Color *background_color,
    const char *utf8_text, int kerning_offset);
int DrawText(const rgb_matrix::Font &font, int x, int y,
    const Color &color, const char *utf8_text);

#endif