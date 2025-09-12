#pragma once

#include <memory>

#include <glm/glm.hpp>

#include "tr_scope.h"

namespace tr {

    class pipeline_factory;

    class clip_scope : public scoped_object
    {
    public:
        struct impl {
            virtual ~impl() = default;
            virtual void apply(const clip_scope& scope) = 0;
            virtual void unapply(const clip_scope& scope) = 0;
        };

        ~clip_scope();
        void apply() override;
        void unapply() override;
        const glm::vec4& clip() const { return m_clip; }

        friend class pipeline_factory;
    private:
        typedef std::unique_ptr<clip_scope::impl> impl_ptr;
        explicit clip_scope(impl_ptr impl, float x1, float y1, float x2, float y2);
        static scoped_object_ptr create(pipeline_factory& engine, float x1, float y1, float x2, float y2);
        impl_ptr m_pimpl;
        glm::vec4 m_clip;
    };
}
