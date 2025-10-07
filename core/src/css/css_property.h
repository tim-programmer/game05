#pragma once

#include <array>
#include <expected>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "css_property_used.h"

namespace css {

    enum class property_index {
        margin_top, margin_right, margin_bottom, margin_left,
        color,
        border_top_left_radius, border_top_right_radius, border_bottom_right_radius, border_bottom_left_radius, 
        border_top_width, border_right_width, border_bottom_width, border_left_width, 
        border_top_style, border_right_style, border_bottom_style, border_left_style, 
        border_top_color, border_right_color, border_bottom_color, border_left_color, 
        bkgnd_color, bkgnd_image, bkgnd_repeat, bckgnd_attachment, bkgnd_position, bkgnd_clip, bkgnd_origin, bkgnd_size,
        box_shadow,
    };

    class property
    {
    public:
        property() = default; // @@@ temporary
        explicit property(property_index index) : m_index(index) {}
        property(property&& rhs) noexcept = default;
        property(const property& rhs) noexcept = default;
        property& operator=(property&& rhs) noexcept = default;
        property& operator=(const property& rhs) noexcept = default;
        virtual ~property() = default;
        void merge(const property& p);
        constexpr property_index index() const noexcept { return m_index; }
        virtual void computedValue(const property_context&) noexcept {}
        virtual void usedValue(const property_context&, element_configuration&) noexcept {}
        static std::expected<property_index, std::string> from_string(std::string_view name);
    private:
        property_index m_index;
    };

    //using property_ptr = std::unique_ptr<property>;
    using property_ptr = std::shared_ptr<property>;

    struct property_list {
        using iterator = std::map<property_index, property_ptr>::iterator;
        std::map<property_index, property_ptr> m_properties;
        // template< class... Args> std::pair<iterator, bool> emplace(Args&&... args) { return m_properties.emplace(std::forward<Args>(args)...); }
        // constexpr std::size_t size() const noexcept { return m_properties.size(); }
        void usedValue(const property_context&, element_configuration&) const noexcept;
        void computedValue(const property_context&) const noexcept;
    };
}