#include "matrixcache.h"

#include <cassert>
#include <iostream>
#include <vector>

#ifdef MATRIX_CACHE_NATIVE
#include "matrix.h"

Matrix *matrix = nullptr;

class BitmapTestApp : public wxApp
{
public:
    bool OnInit() override { return true; }
};

wxIMPLEMENT_APP_NO_MAIN(BitmapTestApp);

void compareNativeRendering()
{
    wxBitmap expected(matrix->width * SIM_PIXEL_TOTAL,
        matrix->height * SIM_PIXEL_TOTAL);
    {
        wxMemoryDC dc(expected);
        dc.SetBackground(*wxBLACK_BRUSH);
        dc.Clear();
        dc.SetPen(*wxBLACK_PEN);
        for (int y = 0; y < matrix->height; ++y)
            for (int x = 0; x < matrix->width; ++x)
                matrix->DrawSquare(dc, x, y);
    }

    wxBitmap actual(expected.GetWidth(), expected.GetHeight());
    {
        wxMemoryDC dc(actual);
        matrix->Render(dc);
    }
    const auto legacyImage = expected.ConvertToImage();
    const auto cachedImage = actual.ConvertToImage();
    const auto bytes = expected.GetWidth() * expected.GetHeight() * 3;
    if (!std::equal(legacyImage.GetData(), legacyImage.GetData() + bytes,
        cachedImage.GetData())) {
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x)
                std::cerr << int(legacyImage.GetRed(x, y)) << '/'
                    << int(cachedImage.GetRed(x, y)) << ' ';
            std::cerr << '\n';
        }
    }
    assert(std::equal(legacyImage.GetData(), legacyImage.GetData() + bytes,
        cachedImage.GetData()));
}

void testNativeBitmap()
{
    auto *frame = new wxFrame(nullptr, wxID_ANY, "Bitmap cache test");
    matrix = new Matrix(frame);
    matrix->SetClientSize(matrix->width * SIM_PIXEL_TOTAL,
        matrix->height * SIM_PIXEL_TOTAL);
    compareNativeRendering();

    matrix->SetPixel(10, 10, 200, 40, 20);
    matrix->RefreshUpdated();
    compareNativeRendering();
    compareNativeRendering();
    assert(!matrix->IsUpdated());

    matrix->SetPixel(10, 10, 0, 0, 0);
    matrix->SetPixel(10, 10, 200, 40, 20);
    matrix->RefreshUpdated();
    compareNativeRendering();

    matrix->Clear();
    matrix->RefreshUpdated();
    compareNativeRendering();
    delete frame;
    matrix = nullptr;
}
#endif

void checkDamage(MatrixDamage damage, int x, int y, int width, int height)
{
    assert(damage.x == x && damage.y == y);
    assert(damage.width == width && damage.height == height);
}

void checkPixel(MatrixCache& cache, int x, int y, rgb_matrix::Color expected)
{
    const auto offset = 3 * (y * cache.RasterWidth() + x);
    const auto *data = cache.Data();
    assert(data[offset] == expected.r);
    assert(data[offset + 1] == expected.g);
    assert(data[offset + 2] == expected.b);
}

void testInitialRaster()
{
    MatrixCache cache(4, 3, 8);
    assert(cache.IsUpdated());
    checkDamage(cache.Update(), 0, 0, 32, 24);
    assert(!cache.IsUpdated());
    for (int y = 0; y < 24; ++y) {
        for (int x = 0; x < 32; ++x) {
            const bool interior = x % 8 >= 1 && x % 8 <= 5 &&
                y % 8 >= 1 && y % 8 <= 5;
            checkPixel(cache, x, y, interior ? rgb_matrix::Color(16, 16, 16) :
                rgb_matrix::Color(0, 0, 0));
        }
    }
    checkDamage(cache.Update(), 0, 0, 0, 0);
}

void testDirtyCells()
{
    MatrixCache cache(4, 3, 8);
    cache.Update();
    const auto bytes = cache.RasterWidth() * cache.RasterHeight() * 3;
    const std::vector<uint8_t> initial(cache.Data(), cache.Data() + bytes);
    cache.SetPixel(2, 1, rgb_matrix::Color(100, 50, 25));
    checkDamage(cache.Update(), 16, 8, 8, 8);
    for (int y = 0; y < 24; ++y) {
        for (int x = 0; x < 32; ++x) {
            if (x >= 17 && x <= 21 && y >= 9 && y <= 13)
                checkPixel(cache, x, y, rgb_matrix::Color(100, 50, 25));
            else {
                const auto offset = 3 * (y * 32 + x);
                checkPixel(cache, x, y, rgb_matrix::Color(initial[offset],
                    initial[offset + 1], initial[offset + 2]));
            }
        }
    }

    cache.SetPixel(2, 1, rgb_matrix::Color(100, 50, 25));
    assert(!cache.IsUpdated());
    cache.SetPixel(0, 0, rgb_matrix::Color(255, 0, 0));
    cache.SetPixel(3, 2, rgb_matrix::Color(0, 255, 0));
    checkDamage(cache.Update(), 0, 0, 32, 24);
    checkPixel(cache, 25, 17, rgb_matrix::Color(0, 255, 0));
}

void testRestoredAndInvalidPixels()
{
    MatrixCache cache(4, 3, 8);
    cache.Update();
    cache.SetPixel(1, 1, rgb_matrix::Color(255, 0, 0));
    cache.SetPixel(1, 1, rgb_matrix::Color(16, 16, 16));
    assert(cache.IsUpdated());
    checkDamage(cache.Update(), 0, 0, 0, 0);
    assert(!cache.IsUpdated());

    cache.SetUpdated();
    checkDamage(cache.Update(), 0, 0, 0, 0);
    cache.SetPixel(-1, 0, rgb_matrix::Color(255, 0, 0));
    cache.SetPixel(4, 0, rgb_matrix::Color(255, 0, 0));
    cache.SetPixel(0, 3, rgb_matrix::Color(255, 0, 0));
    assert(!cache.IsUpdated());

    cache.SetPixel(1, 1, rgb_matrix::Color(255, 0, 0));
    cache.Update();
    cache.Clear();
    checkDamage(cache.Update(), 8, 8, 8, 8);
    checkPixel(cache, 9, 9, rgb_matrix::Color(16, 16, 16));

    cache.GetPixel(0, 0)->r = 90;
    cache.SetUpdated();
    checkDamage(cache.Update(), 0, 0, 8, 8);
    checkPixel(cache, 1, 1, rgb_matrix::Color(90, 16, 16));
}

void testColorTileReuse()
{
    unsigned renderedTiles = 0;
    MatrixCache cache(2, 1, 8, [&renderedTiles](rgb_matrix::Color color, int size) {
        ++renderedTiles;
        std::vector<uint8_t> pixels(size * size * 3);
        for (size_t offset = 0; offset < pixels.size(); offset += 3) {
            pixels[offset] = color.r;
            pixels[offset + 1] = color.g;
            pixels[offset + 2] = color.b;
        }
        return pixels;
    });
    cache.Update();
    assert(renderedTiles == 1);
    cache.SetPixel(0, 0, rgb_matrix::Color(100, 50, 25));
    cache.SetPixel(1, 0, rgb_matrix::Color(100, 50, 25));
    cache.Update();
    assert(renderedTiles == 2);
    checkPixel(cache, 0, 0, rgb_matrix::Color(100, 50, 25));
    cache.Clear();
    cache.Update();
    assert(renderedTiles == 2);
}

int main(int argc, char **argv)
{
#ifdef MATRIX_CACHE_NATIVE
    assert(wxEntryStart(argc, argv));
    assert(wxTheApp->CallOnInit());
#endif
    testInitialRaster();
    testDirtyCells();
    testRestoredAndInvalidPixels();
    testColorTileReuse();
#ifdef MATRIX_CACHE_NATIVE
    testNativeBitmap();
    wxTheApp->OnExit();
    wxEntryCleanup();
    std::cout << "Native wx bitmap pixels match the legacy rectangle renderer.\n";
#endif
    std::cout << "Matrix cache checks passed: LED raster, dirty bounds, unchanged frames, and clearing.\n";
}