#pragma once

#include <memory>

#include <glm/glm.hpp>

#include "tr_scope.h"

namespace tr {

    class graphics_api;

    class clip_scope : public scoped_object<clip_scope>
    {
    public:
        struct impl {
            explicit impl(graphics_api* api) : m_api(api) {}
            virtual ~impl() = default;
            virtual void apply(const clip_scope& scope) const = 0;
            virtual void unapply(const clip_scope& scope) const = 0;
            graphics_api* m_api{ nullptr };
        };

        ~clip_scope() = default;
        void apply() const override { m_pimpl->apply(*this);}
        void unapply() const override { m_pimpl->unapply(*this);}
        void onChange(float x1, float y1, float x2, float y2) { m_clip = glm::vec4(x1, y1, x2, y2); }
        const glm::vec4& clip() const { return m_clip; }

        friend class graphics_api;
    private:
        using impl_ptr = std::unique_ptr<clip_scope::impl>;
        explicit clip_scope(impl_ptr impl, float x1, float y1, float x2, float y2)
            : m_pimpl(std::move(impl))
            , m_clip(x1, y1, x2, y2)
        {}
        impl_ptr m_pimpl;
        glm::vec4 m_clip;
    };
}
