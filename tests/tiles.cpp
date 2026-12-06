#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

#include "lines.h"

namespace {

constexpr int tile_size = 32;

lines generator(uint32_t seed)
{
    lines gen;
    gen.setSeed(seed).setBorder(tile_size / 8, tile_size / 8);
    return gen;
}

image makeSheet(uint32_t seed)
{
    image sheet;
    generator(seed).genTiles(sheet, tile_size, tile_size);
    return sheet;
}

// Ink is dark; both paper fills are light.
bool inked(const image& img, int x, int y)
{
    return img.getPixel(x, y).r < 128;
}

bool sameTile(const image& a, int ax, int ay, const image& b, int bx, int by)
{
    for (int y = 0; y < tile_size; ++y) {
        for (int x = 0; x < tile_size; ++x) {
            if (a.getPixel(ax + x, ay + y) != b.getPixel(bx + x, by + y))
                return false;
        }
    }
    return true;
}

}

TEST(TileSheet, EveryVariantHasTheFortySevenWallShapesThenFloorsAndProps)
{
    const auto gen = generator(1);
    std::set<int> all;
    for (int variant = 0; variant < gen.wallVariants(); ++variant) {
        std::set<int> shapes;
        for (int mask = 0; mask < 256; ++mask)
            shapes.insert(gen.wallTile(static_cast<uint8_t>(mask), variant));
        EXPECT_EQ(shapes.size(), static_cast<size_t>(lines::wall_shapes));
        all.insert(shapes.begin(), shapes.end());
    }
    for (int variant = 0; variant < gen.floorVariants(); ++variant)
        all.insert(gen.floorTile(variant));
    for (int feature = 0; feature < static_cast<int>(lines::prop::count); ++feature)
        all.insert(gen.propTile(static_cast<lines::prop>(feature)));

    // Every index is used exactly once and fits on the sheet.
    EXPECT_EQ(all.size(), static_cast<size_t>(gen.tileCount()));
    EXPECT_EQ(*all.rbegin(), gen.tileCount() - 1);
    EXPECT_LE(gen.tileCount(), lines::sheet_columns * gen.sheetRows());

    // A corner only matters when both edges beside it are walls.
    EXPECT_EQ(gen.wallTile(lines::N | lines::NE), gen.wallTile(lines::N));
    EXPECT_NE(gen.wallTile(lines::N | lines::NE | lines::E), gen.wallTile(lines::N | lines::E));
}

TEST(TileSheet, VariantsAreSpreadAcrossCells)
{
    std::set<int> picked;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const int variant = lines::pickVariant(x, y, 4);
            ASSERT_GE(variant, 0);
            ASSERT_LT(variant, 4);
            picked.insert(variant);
        }
    }
    EXPECT_EQ(picked.size(), 4u);
    EXPECT_EQ(lines::pickVariant(3, 5, 1), 0);
}

TEST(TileSheet, SameSeedGivesTheSameOpaqueSheet)
{
    const auto first = makeSheet(7);
    const auto again = makeSheet(7);
    const auto other = makeSheet(8);
    EXPECT_EQ(first.getData(), again.getData());
    EXPECT_NE(first.getData(), other.getData());
    for (size_t alpha = 3; alpha < first.getData().size(); alpha += 4)
        ASSERT_EQ(first.getData()[alpha], 255) << "pixel " << alpha / 4;
}

TEST(TileSheet, DoorsFollowTheWallsBesideThem)
{
    auto gen = generator(5);
    image sheet;
    gen.genTiles(sheet, tile_size, tile_size);
    const auto origin = [&](int index) {
        return glm::ivec2 { (index % lines::sheet_columns) * tile_size, (index / lines::sheet_columns) * tile_size };
    };
    const auto across = gen.assembleMap(sheet, tile_size, tile_size, { "#+#" });
    const auto horizontal = origin(gen.propTile(lines::prop::door_horizontal));
    EXPECT_TRUE(sameTile(across, tile_size, 0, sheet, horizontal.x, horizontal.y));

    const auto down = gen.assembleMap(sheet, tile_size, tile_size, { "#", "+", "#" });
    const auto vertical = origin(gen.propTile(lines::prop::door_vertical));
    EXPECT_TRUE(sameTile(down, 0, tile_size, sheet, vertical.x, vertical.y));
}

TEST(TileSheet, OutlinesLineUpAcrossTileSeams)
{
    // Edges, outer and inner corners, a pillar, a one-wide corridor, props, and mixed variants.
    const std::vector<std::string> layout = {
        "..........",
        ".###.#..x.",
        ".#.###.$..",
        ".#####..o.",
        "...#..+...",
        ".>,.####..",
        "..........",
    };
    auto gen = generator(3);
    image sheet;
    gen.genTiles(sheet, tile_size, tile_size);
    const auto map = gen.assembleMap(sheet, tile_size, tile_size, layout);

    int crossings = 0;
    // Wobble and pressure are zero where a line meets a tile edge, so ink on one side of a seam
    // must continue on the other.
    for (int seam = tile_size; seam < map.getWidth(); seam += tile_size) {
        for (int y = 0; y < map.getHeight(); ++y) {
            const bool left = inked(map, seam - 1, y);
            EXPECT_EQ(left, inked(map, seam, y)) << "vertical seam x=" << seam << " y=" << y;
            crossings += left;
        }
    }
    for (int seam = tile_size; seam < map.getHeight(); seam += tile_size) {
        for (int x = 0; x < map.getWidth(); ++x) {
            const bool above = inked(map, x, seam - 1);
            EXPECT_EQ(above, inked(map, x, seam)) << "horizontal seam y=" << seam << " x=" << x;
            crossings += above;
        }
    }
    // Guard against a vacuous pass: plenty of outlines do cross seams in this layout.
    EXPECT_GT(crossings, 20);
}
