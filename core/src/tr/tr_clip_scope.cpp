#include <spdlog/spdlog.h>
#include <glad/gl.h>

#include "tr_clip_scope.h"
#include "tr_pipeline_factory.h"

namespace tr {
    
    namespace {
        struct gl_clip_scope : public clip_scope::impl
        {
            void apply(const clip_scope& scope) override 
            {
                auto& rect = scope.clip();
                glScissor(rect.x, rect.y, rect.z, rect.w);
                glEnable(GL_SCISSOR_TEST);
            }
            void unapply(const clip_scope&) override
            {
                glDisable(GL_SCISSOR_TEST);
            }
        };
    }

    clip_scope::~clip_scope() 
    {
    }

    void clip_scope::apply()
    {
        m_pimpl->apply(*this);
    }

    void clip_scope::unapply()
    {
        m_pimpl->unapply(*this);
    }

    clip_scope::clip_scope(impl_ptr impl, float x1, float y1, float x2, float y2)
        : m_pimpl(std::move(impl))
        , m_clip(x1, y1, x2, y2)
    {
    }

    scoped_object_ptr clip_scope::create(pipeline_factory& engine, float x1, float y1, float x2, float y2)
    {
        if(engine.api_name() == "opengl") {
            return scoped_object_ptr{ new clip_scope(std::unique_ptr<clip_scope::impl>(new gl_clip_scope), x1, y1, x2, y2) };
        } else {
            spdlog::critical("unrecognised api specified '{}'", engine.api_name());
            throw std::runtime_error("");
        }
    }
}
