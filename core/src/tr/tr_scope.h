#pragma once

#include <memory>
#include <utility>

namespace tr {

    // Base class for an object that can be scoped.
    template <typename S>
    struct scoped_object
    {
        scoped_object() = default;
        virtual ~scoped_object() = default;
        virtual void apply() const = 0;
        virtual void unapply() const = 0;
        template<typename... Args> void onChange(Args...args) { 
            static_cast<S*>(this)->onChange(std::forward<Args>(args)...);
        }
    };

    template <typename S>
    class scope_guard
    {
    public:
        explicit scope_guard(scoped_object<S>& obj) : obj_(obj) { obj_.apply(); }
        explicit scope_guard(const std::unique_ptr<scoped_object<S>>& pobj) : obj_(*pobj) { obj_.apply(); }
        ~scope_guard() { obj_.unapply(); }
    private:
        scoped_object<S>& obj_;
        scope_guard() = delete;
        scope_guard(const scope_guard&) = delete;
        scope_guard(scope_guard&&) = delete;
        scope_guard& operator=(const scope_guard&) = delete;
        scope_guard& operator=(scope_guard&&) = delete;
    };

}