#pragma once

#include <array>
#include <cstdint>
#include <random>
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

/// Draws hand-drawn ("scribble") wall tiles: paper fills with smooth, wobbly ink outlines.
/// A tile is a wall cell; its mask says which of the 8 neighbours are walls too.
class lines {
public:
    // Neighbour bits of a tile mask.
    enum : uint8_t { N = 1, NE = 2, E = 4, SE = 8, S = 16, SW = 32, W = 64, NW = 128 };
    /// Distinct wall shapes: a corner only matters when both edges next to it are walls.
    static constexpr int wall_tiles = 47;
    /// Sheet index of the plain floor tile, after the wall shapes.
    static constexpr int floor_tile = wall_tiles;
    static constexpr int sheet_columns = 8;
    static constexpr int sheet_rows = 6;

    lines& setThickness(float thickness) { m_thickness = thickness; return *this; }
    /// Largest sideways wobble of a stroke, in pixels.
    lines& setAmplitude(float amplitude) { m_amplitude = amplitude; return *this; }
    /// Wobbles per pixel along a stroke; lower is smoother.
    lines& setWobbleFrequency(float frequency) { m_frequency = frequency; return *this; }
    lines& setBorder(int border_x, int border_y) { m_border = { border_x, border_y }; return *this; }
    lines& setSeed(uint32_t seed) { m_seed = seed; return *this; }
    lines& setColor(const glm::vec4& color) { m_color = color; return *this; }
    lines& setColorA(const glm::vec4& color) { m_color_a = color; return *this; }
    lines& setColorB(const glm::vec4& color) { m_color_b = color; return *this; }

    /// Generate the sheet: the 47 wall shapes then the floor tile, `sheet_columns` per row.
    /// The same seed always produces the same sheet.
    void genTiles(image& img, int tile_w, int tile_h);

    /// Sheet index of the tile for an 8-neighbour wall mask.
    static int tileIndex(uint8_t mask);

private:
    void drawTile(image& img, int ox, int oy, int tile_w, int tile_h, uint8_t mask);
    void drawFloor(image& img, int ox, int oy, int tile_w, int tile_h);
    /// A few faint marks inside a rectangle, like the scuffs in the reference art.
    void drawDetail(image& img, glm::vec2 min, glm::vec2 max, int count);
    /// One wobbly stroke. The wobble fades to zero at both ends so strokes meet exactly.
    void drawLine(image& img, glm::vec2 from, glm::vec2 to, float strength = 1.0f);
    void stamp(image& img, glm::vec2 center, float strength);
    /// A float in [0, 1) built from the raw mt19937 output, so a seed gives the same sheet with
    /// any standard library (std::uniform_real_distribution's algorithm isn't specified).
    float unit();

    float m_thickness { 2.5f };
    float m_amplitude { 1.5f };
    float m_frequency { 0.06f };
    std::array<int, 2> m_border { 8, 8 };
    uint32_t m_seed { 1 };
    glm::vec4 m_color { 0.17f, 0.17f, 0.17f, 1.0f }; // ink
    glm::vec4 m_color_a { 0.96f, 0.95f, 0.92f, 1.0f }; // floor paper
    glm::vec4 m_color_b { 0.87f, 0.85f, 0.80f, 1.0f }; // wall paper
    std::mt19937 m_rng;
};
