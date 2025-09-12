#pragma once

#include <memory>

namespace tr {

    // Base class for an object that can be scoped.
    struct scoped_object
    {
        scoped_object();
        virtual ~scoped_object();
        virtual void apply() = 0;
        virtual void unapply() = 0;
    };

    typedef std::unique_ptr<scoped_object> scoped_object_ptr;

    class scope_guard
    {
    public:
        explicit scope_guard(scoped_object& obj);
        ~scope_guard();
    private:
        scoped_object& obj_;
        scope_guard() = delete;
        scope_guard(const scope_guard&) = delete;
        scope_guard(scope_guard&&) = delete;
        scope_guard& operator=(const scope_guard&) = delete;
        scope_guard& operator=(scope_guard&&) = delete;
    };

}