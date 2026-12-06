#include "lines.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void image::setDimensions(int width, int height)
{
    m_width = std::max(0, width);
    m_height = std::max(0, height);
    m_data.assign(static_cast<size_t>(m_width * m_height) * 4, 255);
    m_ink.assign(static_cast<size_t>(m_width * m_height), 0.0f);
    m_clip = { 0, 0, m_width, m_height };
}

glm::u8vec4 image::getPixel(int x, int y) const
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
        return glm::u8vec4(0);
    const size_t index = static_cast<size_t>(y * m_width + x) * 4;
    return { m_data[index], m_data[index + 1], m_data[index + 2], m_data[index + 3] };
}

static uint8_t toByte(float value)
{
    return static_cast<uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

void image::fill(int x, int y, int width, int height, const glm::vec4& color)
{
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(m_width, x + width), y1 = std::min(m_height, y + height);
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            const size_t index = static_cast<size_t>(py * m_width + px) * 4;
            m_data[index] = toByte(color.r);
            m_data[index + 1] = toByte(color.g);
            m_data[index + 2] = toByte(color.b);
            m_data[index + 3] = 255;
        }
    }
}

void image::setClip(int x, int y, int width, int height)
{
    m_clip = { std::max(0, x), std::max(0, y), std::min(m_width, x + width), std::min(m_height, y + height) };
}

void image::ink(int x, int y, float coverage)
{
    if (x < m_clip.x || y < m_clip.y || x >= m_clip.z || y >= m_clip.w || coverage <= 0.0f)
        return;
    float& cell = m_ink[static_cast<size_t>(y * m_width + x)];
    cell = std::max(cell, std::min(coverage, 1.0f));
}

void image::compositeInk(const glm::vec4& color)
{
    for (size_t pixel = 0; pixel < m_ink.size(); ++pixel) {
        const float amount = m_ink[pixel] * color.a;
        if (amount <= 0.0f)
            continue;
        for (size_t channel = 0; channel < 3; ++channel) {
            uint8_t& value = m_data[pixel * 4 + channel];
            value = toByte(glm::mix(value / 255.0f, color[static_cast<glm::length_t>(channel)], amount));
        }
        m_ink[pixel] = 0.0f;
    }
}

// A corner neighbour only changes the shape when both edges beside it are walls.
static uint8_t reduceMask(uint8_t mask)
{
    auto keepCorner = [&](uint8_t corner, uint8_t first, uint8_t second) {
        if ((mask & first) == 0 || (mask & second) == 0)
            mask = static_cast<uint8_t>(mask & ~corner);
    };
    keepCorner(lines::NE, lines::N, lines::E);
    keepCorner(lines::SE, lines::S, lines::E);
    keepCorner(lines::SW, lines::S, lines::W);
    keepCorner(lines::NW, lines::N, lines::W);
    return mask;
}

// The reduced masks in ascending order; position in this list is the sheet index.
static const std::vector<uint8_t>& distinctMasks()
{
    static const std::vector<uint8_t> masks = [] {
        std::vector<uint8_t> found;
        for (int mask = 0; mask < 256; ++mask) {
            if (reduceMask(static_cast<uint8_t>(mask)) == mask)
                found.push_back(static_cast<uint8_t>(mask));
        }
        return found;
    }();
    return masks;
}

int lines::tileIndex(uint8_t mask)
{
    const auto& masks = distinctMasks();
    const auto it = std::lower_bound(masks.begin(), masks.end(), reduceMask(mask));
    return static_cast<int>(it - masks.begin());
}

void lines::genTiles(image& img, int tile_w, int tile_h)
{
    m_rng.seed(m_seed);
    img.setDimensions(tile_w * sheet_columns, tile_h * sheet_rows);
    const auto& masks = distinctMasks();
    for (int index = 0; index < wall_tiles; ++index) {
        drawTile(img, (index % sheet_columns) * tile_w, (index / sheet_columns) * tile_h, tile_w, tile_h,
            masks[static_cast<size_t>(index)]);
    }
    drawFloor(img, (floor_tile % sheet_columns) * tile_w, (floor_tile / sheet_columns) * tile_h, tile_w, tile_h);
    img.setClip(0, 0, img.getWidth(), img.getHeight());
    img.compositeInk(m_color);
}

void lines::drawFloor(image& img, int ox, int oy, int tile_w, int tile_h)
{
    img.setClip(ox, oy, tile_w, tile_h);
    img.fill(ox, oy, tile_w, tile_h, m_color_a);
    const float inset = static_cast<float>(std::max(m_border[0], m_border[1]));
    drawDetail(img, { ox + inset, oy + inset }, { ox + tile_w - inset, oy + tile_h - inset }, 3);
}

void lines::drawTile(image& img, int ox, int oy, int tile_w, int tile_h, uint8_t mask)
{
    img.setClip(ox, oy, tile_w, tile_h);
    const float left = static_cast<float>(ox), top = static_cast<float>(oy);
    const float right = static_cast<float>(ox + tile_w), bottom = static_cast<float>(oy + tile_h);
    const float bx = static_cast<float>(m_border[0]), by = static_cast<float>(m_border[1]);

    // The wall reaches the tile edge towards wall neighbours and stops a border short of floor.
    const float wl = (mask & W) ? left : left + bx;
    const float wr = (mask & E) ? right : right - bx;
    const float wt = (mask & N) ? top : top + by;
    const float wb = (mask & S) ? bottom : bottom - by;

    img.fill(ox, oy, tile_w, tile_h, m_color_a);
    img.fill(static_cast<int>(wl), static_cast<int>(wt), static_cast<int>(wr - wl), static_cast<int>(wb - wt), m_color_b);

    // Inner corners: both edges are walls but the diagonal is floor, so a floor notch is cut out.
    struct notch {
        uint8_t edges;
        uint8_t corner;
        float x;
        float y;
    };
    const notch notches[] = {
        { N | E, NE, right - bx, top },
        { S | E, SE, right - bx, bottom - by },
        { S | W, SW, left, bottom - by },
        { N | W, NW, left, top },
    };
    for (const auto& cut : notches) {
        if ((mask & cut.edges) == cut.edges && !(mask & cut.corner))
            img.fill(static_cast<int>(cut.x), static_cast<int>(cut.y), m_border[0], m_border[1], m_color_a);
    }

    // Outlines along every wall edge that faces floor.
    if (!(mask & N))
        drawLine(img, { wl, wt }, { wr, wt });
    if (!(mask & S))
        drawLine(img, { wl, wb }, { wr, wb });
    if (!(mask & W))
        drawLine(img, { wl, wt }, { wl, wb });
    if (!(mask & E))
        drawLine(img, { wr, wt }, { wr, wb });
    if ((mask & (N | E)) == (N | E) && !(mask & NE)) {
        drawLine(img, { right - bx, top }, { right - bx, top + by });
        drawLine(img, { right - bx, top + by }, { right, top + by });
    }
    if ((mask & (S | E)) == (S | E) && !(mask & SE)) {
        drawLine(img, { right - bx, bottom }, { right - bx, bottom - by });
        drawLine(img, { right - bx, bottom - by }, { right, bottom - by });
    }
    if ((mask & (S | W)) == (S | W) && !(mask & SW)) {
        drawLine(img, { left + bx, bottom }, { left + bx, bottom - by });
        drawLine(img, { left + bx, bottom - by }, { left, bottom - by });
    }
    if ((mask & (N | W)) == (N | W) && !(mask & NW)) {
        drawLine(img, { left + bx, top }, { left + bx, top + by });
        drawLine(img, { left + bx, top + by }, { left, top + by });
    }

    // Keep detail well away from the tile edges so it never has to line up with a neighbour.
    const float margin = std::max(bx, by) + m_thickness + m_amplitude;
    drawDetail(img, { left + margin, top + margin }, { right - margin, bottom - margin }, 2);
}

void lines::drawDetail(image& img, glm::vec2 min, glm::vec2 max, int count)
{
    if (max.x <= min.x || max.y <= min.y)
        return;
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (int mark = 0; mark < count; ++mark) {
        const glm::vec2 start = min + (max - min) * glm::vec2(unit(m_rng), unit(m_rng));
        const float angle = unit(m_rng) * 2.0f * std::numbers::pi_v<float>;
        const float length = 3.0f + unit(m_rng) * 6.0f;
        const glm::vec2 end = glm::clamp(start + length * glm::vec2(std::cos(angle), std::sin(angle)), min, max);
        drawLine(img, start, end, 0.35f);
    }
}

void lines::drawLine(image& img, glm::vec2 from, glm::vec2 to, float strength)
{
    const glm::vec2 along = to - from;
    const float length = glm::length(along);
    if (length < 0.001f) {
        stamp(img, from, strength);
        return;
    }
    const glm::vec2 normal { -along.y / length, along.x / length };

    // Smooth 1D value noise: random heights at a fixed spacing, eased between.
    std::uniform_real_distribution<float> height(-1.0f, 1.0f);
    const float spacing = 1.0f / std::max(m_frequency, 0.001f);
    std::vector<float> lattice(static_cast<size_t>(length / spacing) + 2);
    for (auto& value : lattice)
        value = height(m_rng);

    // Straight near each end, so two strokes meeting at a point (such as across a tile seam)
    // match pixel for pixel, then the wobble eases in.
    const float straight = m_thickness + 1.0f;
    const int steps = std::max(1, static_cast<int>(std::ceil(length * 2.0f))); // half-pixel spacing
    for (int step = 0; step <= steps; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        const float position = t * length / spacing;
        const size_t cell = std::min(static_cast<size_t>(position), lattice.size() - 2);
        const float blend = glm::smoothstep(0.0f, 1.0f, position - static_cast<float>(cell));
        const float noise = glm::mix(lattice[cell], lattice[cell + 1], blend);
        const float fromEnd = std::min(t, 1.0f - t) * length;
        const float envelope = glm::smoothstep(straight, straight + 8.0f, fromEnd);
        stamp(img, from + along * t + normal * (m_amplitude * envelope * noise), strength);
    }
}

void lines::stamp(image& img, glm::vec2 center, float strength)
{
    // An anti-aliased disc: full coverage inside the radius, fading over one pixel.
    const float radius = m_thickness * 0.5f;
    const int x0 = static_cast<int>(std::floor(center.x - radius - 1.0f));
    const int x1 = static_cast<int>(std::ceil(center.x + radius + 1.0f));
    const int y0 = static_cast<int>(std::floor(center.y - radius - 1.0f));
    const int y1 = static_cast<int>(std::ceil(center.y + radius + 1.0f));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float distance = glm::length(glm::vec2(x + 0.5f, y + 0.5f) - center);
            img.ink(x, y, std::clamp(radius + 0.5f - distance, 0.0f, 1.0f) * strength);
        }
    }
}
