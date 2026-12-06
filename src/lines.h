#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include <glm/glm.hpp>

/// An opaque RGBA8 image with a separate ink layer. Strokes mark ink coverage, and
/// compositeInk() blends it over the pixels once, so overlapping strokes don't darken.
class image {
public:
    image() = default;
    image(int width, int height) { setDimensions(width, height); }

    /// Resize, fill with opaque white and clear the ink.
    void setDimensions(int width, int height);
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    const std::vector<uint8_t>& getData() const { return m_data; }
    /// The pixel at (x, y), or transparent black outside the image.
    glm::u8vec4 getPixel(int x, int y) const;
    void setPixel(int x, int y, glm::u8vec4 color);

    /// Fill a rectangle with an opaque colour (components 0-1).
    void fill(int x, int y, int width, int height, const glm::vec4& color);
    /// Limit ink to a rectangle; strokes that cross its edge are cut there.
    void setClip(int x, int y, int width, int height);
    /// Mark ink coverage (0-1) at a pixel. Overlaps keep the strongest coverage.
    void ink(int x, int y, float coverage);
    /// Blend the ink over the pixels in `color` (components 0-1), then clear it.
    void compositeInk(const glm::vec4& color);

private:
    int m_width { 0 };
    int m_height { 0 };
    std::vector<uint8_t> m_data;
    std::vector<float> m_ink;
    glm::ivec4 m_clip { 0 };
};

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

    lines& setThickness(float thickness) { m_thickness = thickness; return *this; }
    /// Largest sideways wobble of a stroke, in pixels.
    lines& setAmplitude(float amplitude) { m_amplitude = amplitude; return *this; }
    /// Wobbles per pixel along a stroke; lower is smoother.
    lines& setWobbleFrequency(float frequency) { m_frequency = frequency; return *this; }
    /// How much the pen pressure varies the line width, 0 (none) to about 0.5.
    lines& setPressure(float pressure) { m_pressure = pressure; return *this; }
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
        return std::min(tile_w, tile_h) >= 2 * static_cast<int>(std::ceil(inkReach())) + 2;
    }

    /// Generate the sheet. The same settings and seed always produce the same sheet.
    void genTiles(image& img, int tile_w, int tile_h);

    /// Draw a map from a sheet made with these settings. Layout characters: '#' wall,
    /// '.' floor, '+' door (its orientation follows the walls beside it), '>' stairs,
    /// ',' rubble, 'x' crate, '$' chest, 'o' barrel. Variants are picked per cell.
    image assembleMap(const image& sheet, int tile_w, int tile_h, const std::vector<std::string>& layout) const;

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
    void drawPolyline(image& img, const std::vector<glm::vec2>& points, bool closed, float strength = 1.0f);
    void drawEllipse(image& img, glm::vec2 center, glm::vec2 radius, float strength = 1.0f);
    /// One wobbly stroke. It is straight with normal weight near both ends, so strokes meet exactly.
    void drawLine(image& img, glm::vec2 from, glm::vec2 to, float strength = 1.0f);
    void stamp(image& img, glm::vec2 center, float radius, float strength);
    /// How far ink can spread from a stroke's centre line: half the widest pen stroke, the wobble, the
    /// 0.6px soft edge, and half a pixel so the edge pixel's centre stays clear.
    float inkReach() const { return m_thickness * 0.5f * (1.0f + m_pressure) + m_amplitude + 1.5f; }
    /// The border actually drawn: at least inkReach(), so wall outlines never touch the tile edge.
    glm::vec2 edgeBorder() const;
    /// Smooth 1D value noise for one stroke: `count` random heights in [-1, 1].
    std::vector<float> lattice(size_t count);
    /// A float in [0, 1) built from the raw mt19937 output, so a seed gives the same random numbers
    /// with any standard library (std::uniform_real_distribution's algorithm isn't specified).
    /// Sheets can still differ slightly between compilers through floating-point rounding.
    float unit();
    /// Two draws in a fixed order (function arguments are evaluated in an unspecified order).
    glm::vec2 unit2();

    float m_thickness { 2.5f };
    float m_amplitude { 1.5f };
    float m_frequency { 0.06f };
    float m_pressure { 0.25f };
    std::array<int, 2> m_border { 8, 8 };
    uint32_t m_seed { 1 };
    int m_wall_variants { 2 };
    int m_floor_variants { 4 };
    glm::vec4 m_color { 0.17f, 0.17f, 0.17f, 0.92f }; // ink, slightly translucent like real ink
    glm::vec4 m_color_a { 0.96f, 0.95f, 0.92f, 1.0f }; // floor paper
    glm::vec4 m_color_b { 0.87f, 0.85f, 0.80f, 1.0f }; // wall paper
    std::mt19937 m_rng;
};
