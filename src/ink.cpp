#include "ink.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void image::setDimensions(int width, int height, glm::u8vec4 background)
{
    m_width = std::max(0, width);
    m_height = std::max(0, height);
    m_data.resize(static_cast<size_t>(m_width) * static_cast<size_t>(m_height) * 4);
    for (size_t pixel = 0; pixel < m_data.size(); pixel += 4) {
        for (size_t channel = 0; channel < 4; ++channel)
            m_data[pixel + channel] = background[static_cast<glm::length_t>(channel)];
    }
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

static glm::u8vec4 opaque(const glm::vec4& color)
{
    return { toByte(color.r), toByte(color.g), toByte(color.b), 255 };
}

void image::fill(int x, int y, int width, int height, const glm::vec4& color)
{
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(m_width, x + width), y1 = std::min(m_height, y + height);
    const auto solid = opaque(color);
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px)
            setPixel(px, py, solid);
    }
}

void image::fillPolygon(const std::vector<glm::vec2>& points, const glm::vec4& color)
{
    if (points.size() < 3)
        return;
    const auto solid = opaque(color);
    float top = points[0].y, bottom = points[0].y;
    for (const auto& point : points) {
        top = std::min(top, point.y);
        bottom = std::max(bottom, point.y);
    }
    const int y0 = std::max(0, static_cast<int>(std::floor(top)));
    const int y1 = std::min(m_height - 1, static_cast<int>(std::ceil(bottom)));
    std::vector<float> crossings;
    for (int y = y0; y <= y1; ++y) {
        // Where each edge crosses this row's pixel centres; fill between pairs of crossings.
        const float centre = static_cast<float>(y) + 0.5f;
        crossings.clear();
        for (size_t index = 0; index < points.size(); ++index) {
            const glm::vec2 a = points[index], b = points[(index + 1) % points.size()];
            if ((a.y <= centre) != (b.y <= centre))
                crossings.push_back(a.x + (centre - a.y) / (b.y - a.y) * (b.x - a.x));
        }
        std::sort(crossings.begin(), crossings.end());
        for (size_t pair = 0; pair + 1 < crossings.size(); pair += 2) {
            const int x0 = std::max(0, static_cast<int>(std::ceil(crossings[pair] - 0.5f)));
            const int x1 = std::min(m_width - 1, static_cast<int>(std::floor(crossings[pair + 1] - 0.5f)));
            for (int x = x0; x <= x1; ++x)
                setPixel(x, y, solid);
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
        uint8_t* value = &m_data[pixel * 4];
        if (value[3] == 255) {
            for (size_t channel = 0; channel < 3; ++channel)
                value[channel] = toByte(glm::mix(value[channel] / 255.0f, color[static_cast<glm::length_t>(channel)], amount));
            continue;
        }
        // "Over" compositing onto a (partly) transparent pixel.
        const float below = value[3] / 255.0f;
        const float alpha = amount + below * (1.0f - amount);
        for (size_t channel = 0; channel < 3; ++channel) {
            const float mixed = color[static_cast<glm::length_t>(channel)] * amount + value[channel] / 255.0f * below * (1.0f - amount);
            value[channel] = toByte(mixed / alpha);
        }
        value[3] = toByte(alpha);
    }
}

std::vector<glm::vec2> ellipsePoints(glm::vec2 center, glm::vec2 radius, int steps)
{
    std::vector<glm::vec2> points;
    for (int step = 0; step < steps; ++step) {
        const float angle = static_cast<float>(step) * 2.0f * std::numbers::pi_v<float> / static_cast<float>(steps);
        points.push_back(center + radius * glm::vec2(std::cos(angle), std::sin(angle)));
    }
    return points;
}

float pen::unit()
{
    return static_cast<float>(m_rng() >> 8) * (1.0f / 16777216.0f);
}

glm::vec2 pen::unit2()
{
    const float x = unit();
    const float y = unit();
    return { x, y };
}

std::vector<float> pen::lattice(size_t count)
{
    std::vector<float> heights(count);
    for (auto& height : heights)
        height = unit() * 2.0f - 1.0f;
    return heights;
}

void pen::polyline(image& img, const std::vector<glm::vec2>& points, bool closed, float strength)
{
    for (size_t index = 0; index + 1 < points.size(); ++index)
        line(img, points[index], points[index + 1], strength);
    if (closed && points.size() > 2)
        line(img, points.back(), points.front(), strength);
}

void pen::ellipse(image& img, glm::vec2 center, glm::vec2 radius, float strength)
{
    polyline(img, ellipsePoints(center, radius), true, strength);
}

void pen::line(image& img, glm::vec2 from, glm::vec2 to, float strength)
{
    const float base = thickness * 0.5f;
    const glm::vec2 along = to - from;
    const float length = glm::length(along);
    if (length < 0.001f) {
        dot(img, from, base, strength);
        return;
    }
    const glm::vec2 normal { -along.y / length, along.x / length };

    // Smooth 1D value noise for the sideways wobble and for pen pressure.
    const float spacing = 1.0f / std::max(frequency, 0.001f);
    const size_t count = static_cast<size_t>(length / spacing) + 2;
    const auto wobble = lattice(count);
    const auto weight = lattice(count);

    // Straight, at normal weight, near each end, so two strokes meeting at a point (such as
    // across a tile seam) match pixel for pixel; wobble and pressure ease in after that.
    const float straight = thickness + 1.0f;
    const int steps = std::max(1, static_cast<int>(std::ceil(length * 2.0f))); // half-pixel spacing
    for (int step = 0; step <= steps; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        const float position = t * length / spacing;
        const size_t cell = std::min(static_cast<size_t>(position), count - 2);
        const float blend = glm::smoothstep(0.0f, 1.0f, position - static_cast<float>(cell));
        const float envelope = glm::smoothstep(straight, straight + 8.0f, std::min(t, 1.0f - t) * length);
        const float offset = amplitude * envelope * glm::mix(wobble[cell], wobble[cell + 1], blend);
        const float scale = 1.0f + pressure * envelope * glm::mix(weight[cell], weight[cell + 1], blend);
        dot(img, from + along * t + normal * offset, base * scale, strength);
    }
}

void pen::dot(image& img, glm::vec2 center, float radius, float strength)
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
