#pragma once

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>

class ViewportLayout {
public:
    ViewportLayout(glm::ivec2 logical, glm::ivec2 drawable)
        : m_logical(glm::max(logical, glm::ivec2(1)))
        , m_drawable(glm::max(drawable, glm::ivec2(1)))
    {
    }

    glm::ivec2 logicalMapSize() const
    {
        return { std::max(1, static_cast<int>(m_logical.x * 0.8f)),
            std::max(1, static_cast<int>(m_logical.y * 0.8f)) };
    }

    glm::vec2 toDrawable(glm::vec2 logicalPoint) const
    {
        return logicalPoint * glm::vec2(m_drawable) / glm::vec2(m_logical);
    }

    glm::ivec2 drawableMapSize() const
    {
        const auto size = toDrawable(logicalMapSize());
        return { std::max(1L, std::lround(size.x)), std::max(1L, std::lround(size.y)) };
    }

private:
    glm::ivec2 m_logical;
    glm::ivec2 m_drawable;
};
