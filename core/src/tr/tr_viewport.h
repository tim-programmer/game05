#pragma once

#include <tr_scope.h>

namespace tr {
    class viewport final : public scoped_object<viewport> 
    {
    public:
        struct impl
        {
            impl() = default;
            virtual ~impl() = default;
            virtual void apply() const = 0;
            virtual void unapply() const = 0;
        };
        viewport(int x, int y, int width, int height);
        ~viewport() = default;
        void apply() const override { m_pimpl->apply(); }
        void unapply() const override { m_pimpl->unapply(); }
    private:
        friend class graphics_api;
        using impl_ptr = std::unique_ptr<viewport::impl>;
        explicit viewport(impl_ptr impl) : m_pimpl(std::move(impl)) { }
        impl_ptr m_pimpl;
    };
}