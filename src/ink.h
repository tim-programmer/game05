#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include <glm/glm.hpp>

/// An RGBA8 image with a separate ink layer. Strokes mark ink coverage, and compositeInk()
/// blends it over the pixels once, so overlapping strokes don't darken.
class image {
public:
    image() = default;
    image(int width, int height, glm::u8vec4 background = glm::u8vec4(255)) { setDimensions(width, height, background); }

    /// Resize, fill with `background` (opaque white by default) and clear the ink.
    void setDimensions(int width, int height, glm::u8vec4 background = glm::u8vec4(255));
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    const std::vector<uint8_t>& getData() const { return m_data; }
    /// The pixel at (x, y), or transparent black outside the image.
    glm::u8vec4 getPixel(int x, int y) const;
    void setPixel(int x, int y, glm::u8vec4 color);

    /// Fill a rectangle with an opaque colour (components 0-1).
    void fill(int x, int y, int width, int height, const glm::vec4& color);
    /// Fill a polygon (even-odd rule, sampled at pixel centres) with an opaque colour (components 0-1).
    void fillPolygon(const std::vector<glm::vec2>& points, const glm::vec4& color);
    /// Limit ink to a rectangle; strokes that cross its edge are cut there.
    void setClip(int x, int y, int width, int height);
    /// Mark ink coverage (0-1) at a pixel. Overlaps keep the strongest coverage.
    void ink(int x, int y, float coverage);
    /// Draw the ink over the pixels in `color` (components 0-1), then clear it. Over transparent
    /// pixels the ink keeps its own coverage as alpha.
    void compositeInk(const glm::vec4& color);

private:
    int m_width { 0 };
    int m_height { 0 };
    std::vector<uint8_t> m_data;
    std::vector<float> m_ink;
    glm::ivec4 m_clip { 0 };
};

/// Hand-drawn ink strokes: a smooth wobble, pen pressure and a soft edge, all drawn from one
/// seeded random stream so the same seed gives the same drawing.
class pen {
public:
    float thickness { 2.5f };
    /// Largest sideways wobble of a stroke, in pixels.
    float amplitude { 1.5f };
    /// Wobbles per pixel along a stroke; lower is smoother.
    float frequency { 0.06f };
    /// How much pressure varies the line width, 0 (none) to about 0.5.
    float pressure { 0.25f };

    void seed(uint32_t value) { m_rng.seed(value); }

    /// A float in [0, 1) built from the raw mt19937 output, so a seed gives the same random numbers
    /// with any standard library (std::uniform_real_distribution's algorithm isn't specified).
    /// Drawings can still differ slightly between compilers through floating-point rounding.
    float unit();
    /// Two draws in a fixed order (function arguments are evaluated in an unspecified order).
    glm::vec2 unit2();

    /// How far ink can spread from a stroke's centre line: half the widest stroke, the wobble, the
    /// 0.6px soft edge, and half a pixel so an edge pixel's centre stays clear.
    float reach() const { return thickness * 0.5f * (1.0f + pressure) + amplitude + 1.5f; }

    /// One wobbly stroke. It is straight with normal weight near both ends, so strokes meet exactly.
    void line(image& img, glm::vec2 from, glm::vec2 to, float strength = 1.0f);
    void polyline(image& img, const std::vector<glm::vec2>& points, bool closed, float strength = 1.0f);
    void ellipse(image& img, glm::vec2 center, glm::vec2 radius, float strength = 1.0f);
    /// A soft round dot.
    void dot(image& img, glm::vec2 center, float radius, float strength = 1.0f);

private:
    /// Smooth 1D value noise for one stroke: `count` random heights in [-1, 1].
    std::vector<float> lattice(size_t count);

    std::mt19937 m_rng;
};

/// Points around an ellipse, for filling or outlining.
std::vector<glm::vec2> ellipsePoints(glm::vec2 center, glm::vec2 radius, int steps = 24);
