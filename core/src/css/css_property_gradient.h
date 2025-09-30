#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "css_property_angle.h"
#include "css_property_color.h"
#include "css_property_length.h"
#include "css_property_position.h"

namespace css {

    struct color_stop {
        explicit color_stop(const css_color& cc) : m_color(cc) {}
        explicit color_stop(const css_color& cc, const css_length& ll) : m_color(cc), m_length(ll) {}
        explicit color_stop(const css_color& cc, const css_length& ll, const css_length& hint) : m_color(cc), m_length(ll), m_hint(hint) {}
        void fixup() {/* implement https://drafts.csswg.org/css-images-3/#color-stop-fixup */}
        css_color m_color;
        css_length m_length;
        css_length m_hint;
    };

    struct gradient
    {
        virtual ~gradient() = default;
        std::vector<color_stop> m_stops;
    };

    using gradient_ptr = std::unique_ptr<gradient>;

    class linear_gradient : public gradient {
    public:
        linear_gradient() = default;
        linear_gradient& set_angle(const css_angle& angle) { m_angle = angle; return *this; }
        linear_gradient& add_colorstop(const color_stop& cs) { m_stops.emplace_back(cs); return *this; }
        linear_gradient& set_repeating(bool repeat = true) { m_repeating = repeat; return *this; }
    private:
        css_angle m_angle;
        bool m_repeating{ false };
    };

    // using linear_gradient_ptr = std::shared_ptr<linear_gradient>;

    // class radial_gradient {
    // public:
    //     enum class shape{ circle, ellipse };
    //     enum class extent{ closest_corner, closest_side, farthest_corner, farthest_side, numeric };
    //     radial_gradient() = default;
    //     radial_gradient& set_repeating(bool repeat = true) { m_repeating = repeat; return *this; }
    //     radial_gradient& set_shape(shape s) { m_shape = s; return *this; }
    //     radial_gradient& set_extent(extent e) { m_extent = e; return *this; }
    // private:
    //     shape m_shape{ shape::circle };
    //     std::vector<color_stop> m_stops;
    //     std::array<css_position, 2> m_position;
    //     extent m_extent{ extent::farthest_corner };
    //     std::optional<css_length> m_extent_circle;
    //     std::optional<std::array<css_length, 2>> m_extent_ellipse;
    //     bool m_repeating{ false };
    // };

    // using radial_gradiant_ptr = std::shared_ptr<radial_gradient>;

}
