#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

#include "lines.h"

namespace {

constexpr int tile_size = 32;

image makeSheet(uint32_t seed)
{
    image sheet;
    lines().setSeed(seed).setBorder(tile_size / 8, tile_size / 8).genTiles(sheet, tile_size, tile_size);
    return sheet;
}

// A wall map drawn from the sheet, as the map renderer would: each wall cell uses the tile for
// its neighbour mask, and floor cells use the floor tile.
struct drawn_map {
    int width { 0 };
    int height { 0 };
    std::vector<glm::u8vec4> pixels;

    drawn_map(const image& sheet, const std::vector<std::string>& layout)
        : width(static_cast<int>(layout[0].size()) * tile_size)
        , height(static_cast<int>(layout.size()) * tile_size)
        , pixels(static_cast<size_t>(width * height))
    {
        const auto isWall = [&](int x, int y) {
            return y >= 0 && y < static_cast<int>(layout.size()) && x >= 0 && x < static_cast<int>(layout[0].size())
                && layout[static_cast<size_t>(y)][static_cast<size_t>(x)] == '#';
        };
        for (int cy = 0; cy < static_cast<int>(layout.size()); ++cy) {
            for (int cx = 0; cx < static_cast<int>(layout[0].size()); ++cx) {
                int index = lines::floor_tile;
                if (isWall(cx, cy)) {
                    uint8_t mask = 0;
                    const int offsets[8][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };
                    for (int bit = 0; bit < 8; ++bit) {
                        if (isWall(cx + offsets[bit][0], cy + offsets[bit][1]))
                            mask = static_cast<uint8_t>(mask | (1 << bit));
                    }
                    index = lines::tileIndex(mask);
                }
                const int sx = (index % lines::sheet_columns) * tile_size;
                const int sy = (index / lines::sheet_columns) * tile_size;
                for (int y = 0; y < tile_size; ++y) {
                    for (int x = 0; x < tile_size; ++x)
                        pixels[static_cast<size_t>((cy * tile_size + y) * width + cx * tile_size + x)] = sheet.getPixel(sx + x, sy + y);
                }
            }
        }
    }

    // Ink is dark; both paper fills are light.
    bool inked(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= width || y >= height)
            return false;
        return pixels[static_cast<size_t>(y * width + x)].r < 128;
    }
};

}

TEST(TileSheet, HasFortySevenWallShapesPlusFloor)
{
    std::set<int> indices;
    for (int mask = 0; mask < 256; ++mask)
        indices.insert(lines::tileIndex(static_cast<uint8_t>(mask)));
    EXPECT_EQ(indices.size(), static_cast<size_t>(lines::wall_tiles));
    EXPECT_EQ(*indices.begin(), 0);
    EXPECT_EQ(*indices.rbegin(), lines::wall_tiles - 1);
    EXPECT_LT(lines::floor_tile, lines::sheet_columns * lines::sheet_rows);

    // A corner only matters when both edges beside it are walls.
    EXPECT_EQ(lines::tileIndex(lines::N | lines::NE), lines::tileIndex(lines::N));
    EXPECT_NE(lines::tileIndex(lines::N | lines::NE | lines::E), lines::tileIndex(lines::N | lines::E));
}

TEST(TileSheet, SameSeedGivesTheSameOpaqueSheet)
{
    const auto first = makeSheet(7);
    const auto again = makeSheet(7);
    const auto other = makeSheet(8);
    EXPECT_EQ(first.getData(), again.getData());
    EXPECT_NE(first.getData(), other.getData());
    EXPECT_EQ(first.getWidth(), tile_size * lines::sheet_columns);
    EXPECT_EQ(first.getHeight(), tile_size * lines::sheet_rows);
    for (size_t alpha = 3; alpha < first.getData().size(); alpha += 4)
        ASSERT_EQ(first.getData()[alpha], 255) << "pixel " << alpha / 4;
}

TEST(TileSheet, OutlinesLineUpAcrossTileSeams)
{
    // Edges, outer corners, inner corners, a pillar and a one-wide corridor.
    const std::vector<std::string> layout = {
        ".......",
        ".###.#.",
        ".#.###.",
        ".#####.",
        "...#...",
        ".......",
    };
    const drawn_map map(makeSheet(3), layout);

    int crossings = 0;
    // Wobble is zero where a line meets a tile edge, so ink on one side of a seam must continue on the other.
    for (int seam = tile_size; seam < map.width; seam += tile_size) {
        for (int y = 0; y < map.height; ++y) {
            const bool left = map.inked(seam - 1, y);
            const bool right = map.inked(seam, y);
            EXPECT_EQ(left, right) << "vertical seam x=" << seam << " y=" << y;
            crossings += left && right;
        }
    }
    for (int seam = tile_size; seam < map.height; seam += tile_size) {
        for (int x = 0; x < map.width; ++x) {
            const bool above = map.inked(x, seam - 1);
            const bool below = map.inked(x, seam);
            EXPECT_EQ(above, below) << "horizontal seam y=" << seam << " x=" << x;
            crossings += above && below;
        }
    }
    // Guard against a vacuous pass: plenty of outlines do cross seams in this layout.
    EXPECT_GT(crossings, 20);
}
