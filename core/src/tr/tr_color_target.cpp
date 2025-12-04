#include <glad/gl.h>

#include <spdlog/spdlog.h>

#include "tr_color_target.h"

namespace tr {

    color_target::color_target(color_target::impl_ptr api_impl, const color_target_description& desc)
        : m_pimpl(std::move(api_impl))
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

}
