#include <glad/gl.h>

#include <spdlog/spdlog.h>

#include "tr_color_target.h"

namespace tr {

    struct color_target_impl
    {
        color_target_impl() = default;
        explicit color_target_impl(const color_target_description&) {}
        virtual ~color_target_impl() = default;
        virtual void apply() const = 0;
        virtual void update(const color_target_description& desc) = 0;
    };

    namespace {
        GLenum gl_convert_blend_factor(blend_factor bf)
        {
            switch (bf) {
                case blend_factor::zero:                        return GL_ZERO;
                case blend_factor::one:                         return GL_ONE;
                case blend_factor::src_color:                   return GL_SRC_COLOR;
                case blend_factor::one_minus_src_color:         return GL_ONE_MINUS_SRC_ALPHA;
                case blend_factor::dst_color:                   return GL_DST_COLOR;
                case blend_factor::one_minus_dst_color:         return GL_ONE_MINUS_DST_COLOR;
                case blend_factor::src_alpha:                   return GL_SRC_ALPHA;
                case blend_factor::one_minus_src_alpha:         return GL_ONE_MINUS_SRC_ALPHA;
                case blend_factor::dst_alpha:                   return GL_DST_ALPHA;
                case blend_factor::one_minus_dst_alpha:         return GL_ONE_MINUS_DST_ALPHA;
                case blend_factor::const_color:                 return GL_CONSTANT_COLOR;
                case blend_factor::one_minus_const_color:       return GL_ONE_MINUS_CONSTANT_COLOR;
                case blend_factor::src_alpha_saturate:          return GL_SRC_ALPHA_SATURATE;
            }
            spdlog::critical("Unknwon blend factor. {}", static_cast<int>(bf));
            throw std::runtime_error("");
        }

        GLenum gl_convert_blend_op(blend_op op)
        {
            switch(op) {
                case blend_op::add:                 return GL_FUNC_ADD;
                case blend_op::subtract:            return GL_FUNC_SUBTRACT;
                case blend_op::reverse_subtract:    return GL_FUNC_REVERSE_SUBTRACT;
                case blend_op::min:                 return GL_MIN;
                case blend_op::max:                 return GL_MAX;
            }
            spdlog::critical("Unknown blend operation. {}", static_cast<int>(op));
            throw std::runtime_error("");
        }

        struct gl_color_target_impl final : public color_target_impl
        {
            bool m_blend_enabled{ true };
            GLenum m_src_color_blend_factor{ GL_SRC_ALPHA };
            GLenum m_dst_color_blend_factor{ GL_ONE_MINUS_SRC_ALPHA };
            GLenum m_src_alpha_blend_factor{ GL_SRC_ALPHA };
            GLenum m_dst_alpha_blend_factor{ GL_ONE_MINUS_SRC_ALPHA };
            GLenum m_color_blend_op{ GL_FUNC_ADD };
            GLenum m_alpha_blend_op{ GL_FUNC_ADD };

            gl_color_target_impl()
            {
            }

            void apply() const override
            {
                if(m_blend_enabled) {
                    glEnable(GL_BLEND);
                    glBlendFuncSeparate(m_src_color_blend_factor, m_dst_color_blend_factor, m_src_alpha_blend_factor, m_dst_alpha_blend_factor);
                    glBlendEquationSeparate(m_color_blend_op, m_alpha_blend_op);
                } else {
                    glDisable(GL_BLEND);
                }
            }

            void update(const color_target_description& desc) override
            {
                m_blend_enabled = desc.m_blend_enabled;
                m_src_color_blend_factor = gl_convert_blend_factor(desc.m_src_color_blend_factor);
                m_dst_color_blend_factor = gl_convert_blend_factor(desc.m_dst_color_blend_factor);
                m_src_alpha_blend_factor = gl_convert_blend_factor(desc.m_src_alpha_blend_factor);
                m_dst_alpha_blend_factor = gl_convert_blend_factor(desc.m_dst_alpha_blend_factor);
                m_color_blend_op = gl_convert_blend_op(desc.m_color_blend_op);
                m_alpha_blend_op = gl_convert_blend_op(desc.m_alpha_blend_op);
            }

            ~gl_color_target_impl() { }
        };
    }

    color_target::color_target(color_target_impl_ptr impl, const color_target_description& desc)
        : m_pimpl(std::move(impl))
    {
        m_pimpl->update(desc);
    }

    void color_target::apply() const
    {
        m_pimpl->apply();
    }

    void color_target::update(const color_target_description& desc)
    {
        m_pimpl->update(desc);
    }

    color_target_ptr color_target::create(std::string_view api, const color_target_description& desc)
    {
        if(api == "opengl") {
            return std::shared_ptr<color_target>(new color_target(std::make_unique<gl_color_target_impl>(), desc));
        } else {
            spdlog::critical("Unrecognised graphics pipeline given {}.", api);
            throw std::runtime_error("");
        }
    }

}
