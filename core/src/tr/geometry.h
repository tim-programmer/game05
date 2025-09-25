#pragma once

#include <glm/glm.hpp>

namespace tr {

    struct point
    {
        using value_type = int;
        point() = default;
        explicit point(value_type x, value_type y) : m_x(x), m_y(y) {}
        template<typename S = value_type> S x() const { return static_cast<S>(m_x); }
        template<typename S = value_type> S y() const { return static_cast<S>(m_y); }
        value_type m_x{ 0 };
        value_type m_y{ 0 };
    };

    struct rect
    {
        using value_type = int;
        rect() = default;
        explicit rect(value_type left, value_type top, value_type right, value_type bottom) 
            : m_x1(left <= right ? left : right)
            , m_y1(top <= bottom ? top : bottom)
            , m_x2(left <= right ? right : left)
            , m_y2(top <= bottom ? bottom : top)
        {
        }

        static rect from(value_type left, rect::value_type top, value_type width, value_type height)
        {
            return rect(left, top, left + width - 1, top + height - 1);
        }

        template<typename S>
        glm::vec4 scale(S x_scale, S y_scale) const
        {
            return glm::vec4{ static_cast<S>(m_x1) * x_scale, static_cast<S>(m_y1) * y_scale, static_cast<S>(m_x2) * x_scale, static_cast<S>(m_y2) * y_scale };
        }
        
        template<typename S = value_type> S x1() const { return static_cast<S>(m_x1); }
        template<typename S = value_type> S y1() const { return static_cast<S>(m_y1); }
        template<typename S = value_type> S x2() const { return static_cast<S>(m_x2); }
        template<typename S = value_type> S y2() const { return static_cast<S>(m_y2); }

        template<typename S = value_type> S left() const { return static_cast<S>(m_x1); }
        template<typename S = value_type> S top() const { return static_cast<S>(m_y1); }
        template<typename S = value_type> S right() const { return static_cast<S>(m_x2); }
        template<typename S = value_type> S bottom() const { return static_cast<S>(m_y2); }

        template<typename S = value_type> S width() const { return static_cast<S>(m_x2 - m_x1 + 1); }
        template<typename S = value_type> S height() const { return static_cast<S>(m_y2 - m_y1 + 1); }

        template<typename S = value_type> S mid_x() const { return static_cast<S>((m_x2 - m_x1) / 2.0); }
        template<typename S = value_type> S mid_y() const { return static_cast<S>((m_y2 - m_y1) / 2.0); }

        glm::vec4 as_vec4() const { return glm::vec4{ x1<float>(), y1<float>(), x2<float>(), y2<float>() }; };

        rect inset(int amount) const { return rect{ m_x1 + amount, m_y1 + amount, m_x2 - amount, m_y2 - amount }; }
        rect outset(int amount) const { return rect{ m_x1 - amount, m_y1 - amount, m_x2 + amount, m_y2 + amount }; }

        value_type m_x1{ 0 };
        value_type m_y1{ 0 };
        value_type m_x2{ 0 };
        value_type m_y2{ 0 };
    };

}