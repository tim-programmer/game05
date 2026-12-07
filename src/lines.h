#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "ink.h"

/// Draws hand-drawn ("scribble") dungeon tiles: paper fills with smooth, wobbly ink.
/// A wall tile is a wall cell; its mask says which of the 8 neighbours are walls too.
///
/// Sheet layout, `sheet_columns` per row: every wall variant's 47 shapes, then the floor
/// variants, then one tile per prop. Use wallTile(), floorTile() and propTile() for indices.
class lines {
public:
    // Neighbour bits of a wall mask.
    enum : uint8_t { N = 1, NE = 2, E = 4, SE = 8, S = 16, SW = 32, W = 64, NW = 128 };
    /// Single-tile features drawn on floor.
    enum class prop { door_horizontal, door_vertical, stairs, rubble, crate, chest, barrel, count };
    /// Distinct wall shapes: a corner only matters when both edges next to it are walls.
    static constexpr int wall_shapes = 47;
    static constexpr int sheet_columns = 8;

    lines& setThickness(float thickness) { m_pen.thickness = thickness; return *this; }
    /// Largest sideways wobble of a stroke, in pixels.
    lines& setAmplitude(float amplitude) { m_pen.amplitude = amplitude; return *this; }
    /// Wobbles per pixel along a stroke; lower is smoother.
    lines& setWobbleFrequency(float frequency) { m_pen.frequency = frequency; return *this; }
    /// How much the pen pressure varies the line width, 0 (none) to about 0.5.
    lines& setPressure(float pressure) { m_pen.pressure = pressure; return *this; }
    lines& setBorder(int border_x, int border_y) { m_border = { border_x, border_y }; return *this; }
    lines& setSeed(uint32_t seed) { m_seed = seed; return *this; }
    lines& setWallVariants(int count) { m_wall_variants = std::max(1, count); return *this; }
    lines& setFloorVariants(int count) { m_floor_variants = std::max(1, count); return *this; }
    lines& setColor(const glm::vec4& color) { m_color = color; return *this; }
    lines& setColorA(const glm::vec4& color) { m_color_a = color; return *this; }
    lines& setColorB(const glm::vec4& color) { m_color_b = color; return *this; }

    int wallVariants() const { return m_wall_variants; }
    int floorVariants() const { return m_floor_variants; }
    int tileCount() const { return m_wall_variants * wall_shapes + m_floor_variants + static_cast<int>(prop::count); }
    int sheetRows() const { return (tileCount() + sheet_columns - 1) / sheet_columns; }

    /// Sheet index of a wall for an 8-neighbour wall mask; variant wraps around.
    int wallTile(uint8_t mask, int variant = 0) const;
    int floorTile(int variant = 0) const;
    int propTile(prop) const;

    /// Whether tiles this size can hold the current line weight: a wall needs its ink reach on both
    /// sides plus some interior. Smaller tiles still generate, but outlines may break at seams.
    bool fitsTile(int tile_w, int tile_h) const
    {
        return std::min(tile_w, tile_h) >= 2 * static_cast<int>(std::ceil(m_pen.reach())) + 2;
    }

    /// Generate the sheet. The same settings and seed always produce the same sheet.
    void genTiles(image& img, int tile_w, int tile_h);

    /// Draw a map from a sheet made with these settings. Layout characters: '#' wall,
    /// '.' floor, '+' door (its orientation follows the walls beside it), '>' stairs,
    /// ',' rubble, 'x' crate, '$' chest, 'o' barrel. Variants are picked per cell.
    image assembleMap(const image& sheet, int tile_w, int tile_h, const std::vector<std::string>& layout) const;

    /// Sheet index of the wall or floor at a map cell. `isWall(x, y)` says which cells are walls,
    /// including those off the map.
    template<typename IsWall>
    int mapTile(int x, int y, IsWall isWall) const
    {
        if (!isWall(x, y))
            return floorTile(pickVariant(x, y, m_floor_variants));
        constexpr int offsets[8][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };
        uint8_t mask = 0;
        for (int bit = 0; bit < 8; ++bit) {
            if (isWall(x + offsets[bit][0], y + offsets[bit][1]))
                mask = static_cast<uint8_t>(mask | (1 << bit));
        }
        return wallTile(mask, pickVariant(x, y, m_wall_variants));
    }

    /// A small dungeon using every kind of tile, for previews.
    static const std::vector<std::string>& previewLayout();

    /// A stable, well-mixed pick in [0, count) for a cell, so variants don't form a grid.
    static int pickVariant(int x, int y, int count);

private:
    void drawWall(image& img, int ox, int oy, int tile_w, int tile_h, uint8_t mask, int variant);
    void drawFloor(image& img, int ox, int oy, int tile_w, int tile_h, int variant);
    void drawProp(image& img, int ox, int oy, int tile_w, int tile_h, prop);
    /// A few faint marks inside a rectangle, like the scuffs in the reference art.
    void drawScuffs(image& img, glm::vec2 min, glm::vec2 max, int count);
    /// The border actually drawn: at least the pen's reach, so wall outlines never touch the tile edge.
    glm::vec2 edgeBorder() const;

    std::array<int, 2> m_border { 8, 8 };
    uint32_t m_seed { 1 };
    int m_wall_variants { 2 };
    int m_floor_variants { 4 };
    glm::vec4 m_color { 0.17f, 0.17f, 0.17f, 0.92f }; // ink, slightly translucent like real ink
    glm::vec4 m_color_a { 0.96f, 0.95f, 0.92f, 1.0f }; // floor paper
    glm::vec4 m_color_b { 0.87f, 0.85f, 0.80f, 1.0f }; // wall paper
    pen m_pen;
};
