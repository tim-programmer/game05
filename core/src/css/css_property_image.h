#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "css_property_gradient.h"

namespace css {

    struct css_image {
        css_image() = default;
        ~css_image() = default;
        explicit css_image(bool is_none) : m_none(is_none) {}
        explicit css_image(std::string_view url) : m_url(url) {}
        explicit css_image(gradient_ptr&& gradp) : m_gradient(std::move(gradp)) {}

        css_image(css_image&&) = default;
        css_image& operator=(css_image&&) = default;

        bool m_none{ false };
        std::string m_url;
        gradient_ptr m_gradient;
    };

}
