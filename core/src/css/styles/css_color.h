#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace css {

    class css_color {
    public:
        css_color() = default;
        explicit css_color(uint8_t r, uint8_t g, uint8_t b) : m_rgba{ r / 255.0f, g / 255.0f, b / 255.0f, 1.f } {}
        void set_rgba(float r, float g, float b, float a) noexcept { m_rgba[0] = r; m_rgba[1] = g; m_rgba[2] = b; m_rgba[3] = a; }
        void set_rgba_u8(uint8_t r, uint8_t g, uint8_t b, uint8_t a) noexcept {
            m_rgba[0] = r / 255.0f;
            m_rgba[1] = g / 255.0f;
            m_rgba[2] = b / 255.0f;
            m_rgba[3] = a / 255.0f;
        }
        bool set_hash(std::string_view hash) noexcept;
        void set_use_current() noexcept { m_use_current_color = true; }
        static bool get_color_by_name(std::string_view name, css_color& c);
        static bool get_color_by_system_name(std::string_view name, css_color& c);
        uint32_t as_rgba_uint32() const noexcept;
        std::string to_string();
    private:
        // initial value of color property is 'CanvasText'
        std::array<float, 4> m_rgba{ 0.f, 0.f, 0.f, 1.f };
        bool m_use_current_color{ false };
    };

}
