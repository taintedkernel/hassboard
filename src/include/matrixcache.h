#ifndef MATRIXCACHE_H
#define MATRIXCACHE_H

#include <graphics.h>

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

struct MatrixDamage {
    int x = 0, y = 0, width = 0, height = 0;
};

class MatrixCache
{
public:
    using TileRenderer = std::function<std::vector<uint8_t>(rgb_matrix::Color, int)>;

    MatrixCache(int width, int height, int pixelSize, TileRenderer renderTile = {}) :
        width(width), height(height), pixelSize(pixelSize), renderTile(std::move(renderTile)),
        grid(width * height, rgb_matrix::Color(16, 16, 16)),
        previous(width * height), candidates(width * height, true),
        raster(width * pixelSize * height * pixelSize * 3, 0) {}

    bool IsUpdated() const { return updated; }
    int RasterWidth() const { return width * pixelSize; }
    int RasterHeight() const { return height * pixelSize; }
    uint8_t *Data() { return raster.data(); }

    void SetUpdated() {
        std::fill(candidates.begin(), candidates.end(), true);
        updated = true;
    }

    void ClearUpdated() {
        std::fill(candidates.begin(), candidates.end(), false);
        updated = false;
    }

    void Clear() {
        std::fill(grid.begin(), grid.end(), rgb_matrix::Color(16, 16, 16));
        SetUpdated();
    }

    void SetPixel(int x, int y, rgb_matrix::Color color) {
        auto *pixel = GetPixel(x, y);
        if (pixel == nullptr || Equal(*pixel, color))
            return;
        *pixel = color;
        candidates[y * width + x] = true;
        updated = true;
    }

    rgb_matrix::Color *GetPixel(int x, int y) {
        if (x < 0 || y < 0 || x >= width || y >= height)
            return nullptr;
        return &grid[y * width + x];
    }

    MatrixDamage Update() {
        if (!updated)
            return {};

        int left = width, top = height, right = -1, bottom = -1;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto index = y * width + x;
                if (!candidates[index])
                    continue;
                candidates[index] = false;
                const auto color = grid[index];
                if (Equal(color, previous[index]))
                    continue;

                previous[index] = color;
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x);
                bottom = std::max(bottom, y);
                if (renderTile) {
                    const auto key = (uint32_t(color.r) << 16) |
                        (uint32_t(color.g) << 8) | uint32_t(color.b);
                    auto tile = colorTiles.find(key);
                    if (tile == colorTiles.end()) {
                        if (colorTiles.size() >= maxColorTiles)
                            colorTiles.clear();
                        tile = colorTiles.emplace(key, renderTile(color, pixelSize)).first;
                    }
                    for (int row = 0; row < pixelSize; ++row) {
                        const auto offset = 3 * ((y * pixelSize + row) *
                            RasterWidth() + x * pixelSize);
                        std::copy_n(tile->second.data() + row * pixelSize * 3,
                            pixelSize * 3, raster.data() + offset);
                    }
                    continue;
                }
                for (int row = 1; row < pixelSize - 2; ++row) {
                    for (int column = 1; column < pixelSize - 2; ++column) {
                        const auto offset = 3 * ((y * pixelSize + row) *
                            RasterWidth() + x * pixelSize + column);
                        raster[offset] = color.r;
                        raster[offset + 1] = color.g;
                        raster[offset + 2] = color.b;
                    }
                }
            }
        }
        updated = false;
        if (right < 0)
            return {};
        return {left * pixelSize, top * pixelSize,
            (right - left + 1) * pixelSize, (bottom - top + 1) * pixelSize};
    }

private:
    int width, height, pixelSize;
    TileRenderer renderTile;
    static constexpr size_t maxColorTiles = 4096;
    std::unordered_map<uint32_t, std::vector<uint8_t>> colorTiles;
    std::vector<rgb_matrix::Color> grid, previous;
    std::vector<bool> candidates;
    std::vector<uint8_t> raster;
    bool updated = true;

    static bool Equal(rgb_matrix::Color first, rgb_matrix::Color second) {
        return first.r == second.r && first.g == second.g && first.b == second.b;
    }
};

#endif