#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace tr {

    class color_target;
    using color_target_ptr = std::shared_ptr<color_target>;

    enum class blend_factor
    {
        zero,
        one,
        src_color,
        one_minus_src_color,
        dst_color,
        one_minus_dst_color,
        src_alpha,
        one_minus_src_alpha,
        dst_alpha,
        one_minus_dst_alpha,
        const_color,
        one_minus_const_color,
        src_alpha_saturate,
    };

    enum class blend_op
    {
        add,                    ///!< (source * source_factor) + (dest * dest_factor)
        subtract,               ///!< (source * source_factor) - (dest * dest_factor)
        reverse_subtract,       ///!< (dest * dest_factor) - (source * source_factor)
        min,                    ///!< min(source, dest)
        max,                    ///!< max(source, dest)
    };

    /// Used to initialisae a color target object, this describes how we want the
    /// target to behave.
    struct color_target_description
    {
        bool m_blend_enabled{ true };
        blend_factor m_src_color_blend_factor{ blend_factor::src_alpha };
        blend_factor m_dst_color_blend_factor{ blend_factor::one_minus_src_alpha };
        blend_factor m_src_alpha_blend_factor{ blend_factor::src_alpha };
        blend_factor m_dst_alpha_blend_factor{ blend_factor::one_minus_src_alpha };
        blend_op m_color_blend_op{ blend_op::add };
        blend_op m_alpha_blend_op{ blend_op::add };

        // texture format
        // depth/stencil format?
    };

    class color_target
    {
    public:
        struct impl
        {
            impl() = default;
            explicit impl(const color_target_description&) {}
            virtual ~impl() = default;
            virtual void apply() const = 0;
            virtual void update(const color_target_description& desc) = 0;
        };

        color_target() = delete;
        ~color_target() = default;

        void update(const color_target_description& desc);
        void apply() const;

        // movable
        color_target(color_target&&) noexcept = default;
        color_target& operator=(color_target&&) noexcept = default;

        friend class graphics_api;
    private:
        using impl_ptr = std::unique_ptr<impl>;
        explicit color_target(impl_ptr api_impl, const color_target_description& desc);
        impl_ptr m_pimpl{ };
    };

}
