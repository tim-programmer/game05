#include "lines.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void image::setDimensions(int width, int height)
{
    m_width = std::max(0, width);
    m_height = std::max(0, height);
    m_data.assign(static_cast<size_t>(m_width) * static_cast<size_t>(m_height) * 4, 255);
    m_ink.assign(static_cast<size_t>(m_width) * static_cast<size_t>(m_height), 0.0f);
    m_clip = { 0, 0, m_width, m_height };
}

glm::u8vec4 image::getPixel(int x, int y) const
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
        return glm::u8vec4(0);
    const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x)) * 4;
    return { m_data[index], m_data[index + 1], m_data[index + 2], m_data[index + 3] };
}

void image::setPixel(int x, int y, glm::u8vec4 color)
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height)
        return;
    const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x)) * 4;
    for (size_t channel = 0; channel < 4; ++channel)
        m_data[index + channel] = color[static_cast<glm::length_t>(channel)];
}

static uint8_t toByte(float value)
{
    return static_cast<uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

void image::fill(int x, int y, int width, int height, const glm::vec4& color)
{
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(m_width, x + width), y1 = std::min(m_height, y + height);
    const glm::u8vec4 opaque { toByte(color.r), toByte(color.g), toByte(color.b), 255 };
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px)
            setPixel(px, py, opaque);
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
    float& cell = m_ink[static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x)];
    cell = std::max(cell, std::min(coverage, 1.0f));
}

void image::compositeInk(const glm::vec4& color)
{
    for (size_t pixel = 0; pixel < m_ink.size(); ++pixel) {
        const float amount = m_ink[pixel] * color.a;
        m_ink[pixel] = 0.0f;
        if (amount <= 0.0f)
            continue;
        for (size_t channel = 0; channel < 3; ++channel) {
            uint8_t& value = m_data[pixel * 4 + channel];
            value = toByte(glm::mix(value / 255.0f, color[static_cast<glm::length_t>(channel)], amount));
        }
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

// The reduced masks in ascending order; position in this list is the shape number.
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

static int wrap(int value, int count)
{
    return ((value % count) + count) % count;
}

int lines::wallTile(uint8_t mask, int variant) const
{
    const auto& masks = distinctMasks();
    const int shape = static_cast<int>(std::lower_bound(masks.begin(), masks.end(), reduceMask(mask)) - masks.begin());
    return wrap(variant, m_wall_variants) * wall_shapes + shape;
}

int lines::floorTile(int variant) const
{
    return m_wall_variants * wall_shapes + wrap(variant, m_floor_variants);
}

int lines::propTile(prop feature) const
{
    return m_wall_variants * wall_shapes + m_floor_variants + static_cast<int>(feature);
}

const std::vector<std::string>& lines::previewLayout()
{
    static const std::vector<std::string> layout = {
        "############",
        "#....#.....#",
        "#.x..+..,..#",
        "#....#..$..#",
        "##+###.....#",
        "#..........#",
        "#.o..###.>.#",
        "#....#.....#",
        "############",
    };
    return layout;
}

int lines::pickVariant(int x, int y, int count)
{
    if (count <= 1)
        return 0;
    uint32_t hash = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;
    return static_cast<int>(hash % static_cast<uint32_t>(count));
}

void lines::genTiles(image& img, int tile_w, int tile_h)
{
    m_rng.seed(m_seed);
    img.setDimensions(tile_w * sheet_columns, tile_h * sheetRows());
    const auto origin = [&](int index) {
        return glm::ivec2 { (index % sheet_columns) * tile_w, (index / sheet_columns) * tile_h };
    };
    const auto& masks = distinctMasks();
    for (int variant = 0; variant < m_wall_variants; ++variant) {
        for (int shape = 0; shape < wall_shapes; ++shape) {
            const auto at = origin(variant * wall_shapes + shape);
            drawWall(img, at.x, at.y, tile_w, tile_h, masks[static_cast<size_t>(shape)], variant);
        }
    }
    for (int variant = 0; variant < m_floor_variants; ++variant) {
        const auto at = origin(floorTile(variant));
        drawFloor(img, at.x, at.y, tile_w, tile_h, variant);
    }
    for (int feature = 0; feature < static_cast<int>(prop::count); ++feature) {
        const auto at = origin(propTile(static_cast<prop>(feature)));
        drawProp(img, at.x, at.y, tile_w, tile_h, static_cast<prop>(feature));
    }
    img.setClip(0, 0, img.getWidth(), img.getHeight());
    img.compositeInk(m_color);
}

glm::vec2 lines::edgeBorder() const
{
    const float reach = std::ceil(inkReach());
    return { std::max(static_cast<float>(m_border[0]), reach), std::max(static_cast<float>(m_border[1]), reach) };
}

image lines::assembleMap(const image& sheet, int tile_w, int tile_h, const std::vector<std::string>& layout) const
{
    // A sheet made with other settings would put tiles at other positions.
    if (sheet.getWidth() != sheet_columns * tile_w || sheet.getHeight() != sheetRows() * tile_h)
        return {};
    const int rows = static_cast<int>(layout.size());
    const int columns = rows ? static_cast<int>(layout[0].size()) : 0;
    const auto cell = [&](int x, int y) {
        return (x >= 0 && y >= 0 && y < rows && x < static_cast<int>(layout[static_cast<size_t>(y)].size()))
            ? layout[static_cast<size_t>(y)][static_cast<size_t>(x)] : '.';
    };
    const auto isWall = [&](int x, int y) { return cell(x, y) == '#'; };

    image map(columns * tile_w, rows * tile_h);
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            int index = floorTile(pickVariant(x, y, m_floor_variants));
            switch (cell(x, y)) {
            case '#': {
                const int offsets[8][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };
                uint8_t mask = 0;
                for (int bit = 0; bit < 8; ++bit) {
                    if (isWall(x + offsets[bit][0], y + offsets[bit][1]))
                        mask = static_cast<uint8_t>(mask | (1 << bit));
                }
                index = wallTile(mask, pickVariant(x, y, m_wall_variants));
                break;
            }
            case '+':
                index = propTile(isWall(x - 1, y) && isWall(x + 1, y) ? prop::door_horizontal : prop::door_vertical);
                break;
            case '>': index = propTile(prop::stairs); break;
            case ',': index = propTile(prop::rubble); break;
            case 'x': index = propTile(prop::crate); break;
            case '$': index = propTile(prop::chest); break;
            case 'o': index = propTile(prop::barrel); break;
            default: break;
            }
            const int sx = (index % sheet_columns) * tile_w;
            const int sy = (index / sheet_columns) * tile_h;
            for (int py = 0; py < tile_h; ++py) {
                for (int px = 0; px < tile_w; ++px)
                    map.setPixel(x * tile_w + px, y * tile_h + py, sheet.getPixel(sx + px, sy + py));
            }
        }
    }
    return map;
}

void lines::drawFloor(image& img, int ox, int oy, int tile_w, int tile_h, int variant)
{
    img.setClip(ox, oy, tile_w, tile_h);
    img.fill(ox, oy, tile_w, tile_h, m_color_a);
    // Marks stay clear of the edges so they never have to line up with a neighbour.
    const float inset = std::max(edgeBorder().x, edgeBorder().y);
    const glm::vec2 min { ox + inset, oy + inset };
    const glm::vec2 max { ox + tile_w - inset, oy + tile_h - inset };
    if (max.x <= min.x || max.y <= min.y)
        return;
    switch (variant % 4) {
    case 0:
        drawScuffs(img, min, max, 3);
        break;
    case 1: { // a crack
        std::vector<glm::vec2> crack { min + (max - min) * unit2() };
        for (int step = 0; step < 4; ++step) {
            const float angle = unit() * 2.0f * std::numbers::pi_v<float>;
            crack.push_back(glm::clamp(crack.back() + 6.0f * glm::vec2(std::cos(angle), std::sin(angle)), min, max));
        }
        drawPolyline(img, crack, false, 0.4f);
        break;
    }
    case 2: // pebbles, kept wholly inside the marked area
        for (int pebble = 0; pebble < 3; ++pebble) {
            const glm::vec2 room = (max - min) * 0.5f;
            const float radius = std::min(1.5f + unit() * 1.5f, std::min(room.x / 1.3f, room.y));
            const glm::vec2 extent { radius * 1.3f, radius };
            drawEllipse(img, glm::mix(min + extent, max - extent, unit2()), extent, 0.4f);
        }
        break;
    default: // specks
        for (int speck = 0; speck < 10; ++speck)
            stamp(img, min + (max - min) * unit2(), 0.5f + unit() * 0.6f, 0.45f);
        break;
    }
}

void lines::drawWall(image& img, int ox, int oy, int tile_w, int tile_h, uint8_t mask, int variant)
{
    img.setClip(ox, oy, tile_w, tile_h);
    const float left = static_cast<float>(ox), top = static_cast<float>(oy);
    const float right = static_cast<float>(ox + tile_w), bottom = static_cast<float>(oy + tile_h);
    const float bx = edgeBorder().x, by = edgeBorder().y;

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
            img.fill(static_cast<int>(cut.x), static_cast<int>(cut.y), static_cast<int>(bx), static_cast<int>(by), m_color_a);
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
    if ((mask & (N | E)) == (N | E) && !(mask & NE))
        drawPolyline(img, { { right - bx, top }, { right - bx, top + by }, { right, top + by } }, false);
    if ((mask & (S | E)) == (S | E) && !(mask & SE))
        drawPolyline(img, { { right - bx, bottom }, { right - bx, bottom - by }, { right, bottom - by } }, false);
    if ((mask & (S | W)) == (S | W) && !(mask & SW))
        drawPolyline(img, { { left + bx, bottom }, { left + bx, bottom - by }, { left, bottom - by } }, false);
    if ((mask & (N | W)) == (N | W) && !(mask & NW))
        drawPolyline(img, { { left + bx, top }, { left + bx, top + by }, { left, top + by } }, false);

    // Interior detail, kept well away from the tile edges: scuffs, or a patch of pen hatching.
    const float margin = std::max(bx, by) + inkReach();
    const glm::vec2 min { left + margin, top + margin }, max { right - margin, bottom - margin };
    if (max.x <= min.x || max.y <= min.y)
        return;
    const float length = std::min(max.x - min.x, max.y - min.y) * 0.4f;
    const glm::vec2 slope = glm::vec2(1.0f, -1.0f) * (length / std::numbers::sqrt2_v<float>);
    // The hatch patch spans its slope plus the spacing of four strokes; use scuffs where it doesn't fit.
    const glm::vec2 extent { slope.x + 5.4f * m_thickness, -slope.y };
    if (variant % 2 == 0 || max.x - min.x < extent.x || max.y - min.y < extent.y) {
        drawScuffs(img, min, max, 2);
        return;
    }
    const glm::vec2 patch { min.x + unit() * (max.x - min.x - extent.x), min.y + extent.y + unit() * (max.y - min.y - extent.y) };
    for (int hatch = 0; hatch < 4; ++hatch) {
        const glm::vec2 start = patch + glm::vec2(1.8f * m_thickness * static_cast<float>(hatch), 0.0f);
        drawLine(img, start, start + slope * (0.75f + 0.25f * unit()), 0.4f);
    }
}

void lines::drawProp(image& img, int ox, int oy, int tile_w, int tile_h, prop feature)
{
    img.setClip(ox, oy, tile_w, tile_h);
    img.fill(ox, oy, tile_w, tile_h, m_color_a);
    // Props are laid out inside the tile less the ink reach, so nothing has to match across a seam.
    const float reach = inkReach();
    const glm::vec2 corner { ox + reach, oy + reach };
    const glm::vec2 size { tile_w - 2.0f * reach, tile_h - 2.0f * reach };
    if (size.x <= 0.0f || size.y <= 0.0f)
        return;
    const auto at = [&](float fx, float fy) { return corner + size * glm::vec2(fx, fy); };
    const auto box = [&](glm::vec2 min, glm::vec2 max) {
        img.fill(static_cast<int>(min.x), static_cast<int>(min.y), static_cast<int>(max.x - min.x), static_cast<int>(max.y - min.y), m_color_b);
        drawPolyline(img, { min, { max.x, min.y }, max, { min.x, max.y } }, true);
    };

    switch (feature) {
    case prop::door_horizontal: {
        const glm::vec2 min = at(0.0f, 0.38f), max = at(1.0f, 0.62f);
        box(min, max);
        for (float plank : { 0.33f, 0.5f, 0.67f })
            drawLine(img, { at(plank, 0).x, min.y }, { at(plank, 0).x, max.y }, 0.5f);
        break;
    }
    case prop::door_vertical: {
        const glm::vec2 min = at(0.38f, 0.0f), max = at(0.62f, 1.0f);
        box(min, max);
        for (float plank : { 0.33f, 0.5f, 0.67f })
            drawLine(img, { min.x, at(0, plank).y }, { max.x, at(0, plank).y }, 0.5f);
        break;
    }
    case prop::stairs:
        drawLine(img, at(0.2f, 0.2f), at(0.2f, 0.8f));
        drawLine(img, at(0.8f, 0.2f), at(0.8f, 0.8f));
        for (int step = 0; step < 5; ++step) {
            const float y = 0.25f + 0.13f * static_cast<float>(step);
            const float inset = 0.03f * static_cast<float>(step);
            drawLine(img, at(0.2f + inset, y), at(0.8f - inset, y), 0.8f);
        }
        break;
    case prop::rubble:
        for (int stone = 0; stone < 5; ++stone) {
            const glm::vec2 spot = unit2();
            const glm::vec2 center = at(0.25f + 0.5f * spot.x, 0.25f + 0.5f * spot.y);
            const float radius = size.x * (0.04f + 0.05f * unit());
            std::vector<glm::vec2> outline;
            for (int point = 0; point < 5; ++point) {
                const float angle = (static_cast<float>(point) + 0.4f * unit()) * 2.0f * std::numbers::pi_v<float> / 5.0f;
                outline.push_back(center + radius * (0.7f + 0.4f * unit()) * glm::vec2(std::cos(angle), std::sin(angle)));
            }
            drawPolyline(img, outline, true, 0.8f);
        }
        break;
    case prop::crate:
        box(at(0.25f, 0.25f), at(0.75f, 0.75f));
        drawLine(img, at(0.25f, 0.25f), at(0.75f, 0.75f), 0.7f);
        drawLine(img, at(0.75f, 0.25f), at(0.25f, 0.75f), 0.7f);
        break;
    case prop::chest:
        box(at(0.2f, 0.32f), at(0.8f, 0.72f));
        drawLine(img, at(0.2f, 0.45f), at(0.8f, 0.45f), 0.8f);
        drawPolyline(img, { at(0.46f, 0.42f), at(0.54f, 0.42f), at(0.54f, 0.52f), at(0.46f, 0.52f) }, true, 0.9f);
        break;
    case prop::barrel:
        drawEllipse(img, at(0.5f, 0.5f), size * 0.28f);
        drawEllipse(img, at(0.5f, 0.5f), size * 0.18f, 0.6f);
        break;
    case prop::count:
        break;
    }
}

float lines::unit()
{
    return static_cast<float>(m_rng() >> 8) * (1.0f / 16777216.0f);
}

glm::vec2 lines::unit2()
{
    const float x = unit();
    const float y = unit();
    return { x, y };
}

std::vector<float> lines::lattice(size_t count)
{
    std::vector<float> heights(count);
    for (auto& height : heights)
        height = unit() * 2.0f - 1.0f;
    return heights;
}

void lines::drawScuffs(image& img, glm::vec2 min, glm::vec2 max, int count)
{
    if (max.x <= min.x || max.y <= min.y)
        return;
    for (int mark = 0; mark < count; ++mark) {
        const glm::vec2 start = min + (max - min) * unit2();
        const float angle = unit() * 2.0f * std::numbers::pi_v<float>;
        const float length = 3.0f + unit() * 6.0f;
        const glm::vec2 end = glm::clamp(start + length * glm::vec2(std::cos(angle), std::sin(angle)), min, max);
        drawLine(img, start, end, 0.35f);
    }
}

void lines::drawPolyline(image& img, const std::vector<glm::vec2>& points, bool closed, float strength)
{
    for (size_t index = 0; index + 1 < points.size(); ++index)
        drawLine(img, points[index], points[index + 1], strength);
    if (closed && points.size() > 2)
        drawLine(img, points.back(), points.front(), strength);
}

void lines::drawEllipse(image& img, glm::vec2 center, glm::vec2 radius, float strength)
{
    std::vector<glm::vec2> outline;
    for (int step = 0; step < 24; ++step) {
        const float angle = static_cast<float>(step) * 2.0f * std::numbers::pi_v<float> / 24.0f;
        outline.push_back(center + radius * glm::vec2(std::cos(angle), std::sin(angle)));
    }
    drawPolyline(img, outline, true, strength);
}

void lines::drawLine(image& img, glm::vec2 from, glm::vec2 to, float strength)
{
    const float base = m_thickness * 0.5f;
    const glm::vec2 along = to - from;
    const float length = glm::length(along);
    if (length < 0.001f) {
        stamp(img, from, base, strength);
        return;
    }
    const glm::vec2 normal { -along.y / length, along.x / length };

    // Smooth 1D value noise for the sideways wobble and for pen pressure.
    const float spacing = 1.0f / std::max(m_frequency, 0.001f);
    const size_t count = static_cast<size_t>(length / spacing) + 2;
    const auto wobble = lattice(count);
    const auto pressure = lattice(count);

    // Straight, at normal weight, near each end, so two strokes meeting at a point (such as
    // across a tile seam) match pixel for pixel; wobble and pressure ease in after that.
    const float straight = m_thickness + 1.0f;
    const int steps = std::max(1, static_cast<int>(std::ceil(length * 2.0f))); // half-pixel spacing
    for (int step = 0; step <= steps; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        const float position = t * length / spacing;
        const size_t cell = std::min(static_cast<size_t>(position), count - 2);
        const float blend = glm::smoothstep(0.0f, 1.0f, position - static_cast<float>(cell));
        const float envelope = glm::smoothstep(straight, straight + 8.0f, std::min(t, 1.0f - t) * length);
        const float offset = m_amplitude * envelope * glm::mix(wobble[cell], wobble[cell + 1], blend);
        const float weight = 1.0f + m_pressure * envelope * glm::mix(pressure[cell], pressure[cell + 1], blend);
        stamp(img, from + along * t + normal * offset, base * weight, strength);
    }
}

void lines::stamp(image& img, glm::vec2 center, float radius, float strength)
{
    // An anti-aliased disc with a soft 1.2px edge, which reads more like ink than a hard ramp.
    constexpr float softness = 0.6f;
    const int x0 = static_cast<int>(std::floor(center.x - radius - 1.0f));
    const int x1 = static_cast<int>(std::ceil(center.x + radius + 1.0f));
    const int y0 = static_cast<int>(std::floor(center.y - radius - 1.0f));
    const int y1 = static_cast<int>(std::ceil(center.y + radius + 1.0f));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float distance = glm::length(glm::vec2(x + 0.5f, y + 0.5f) - center);
            img.ink(x, y, (1.0f - glm::smoothstep(radius - softness, radius + softness, distance)) * strength);
        }
    }
}
