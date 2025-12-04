#pragma once

#include <string>
#include <memory>
#include <vector>

namespace core {

    class event
    {
    public:
        // XXX replace with something better.
        void setEvent(void* ctx) { m_context = ctx; }
        void* getEvent() const { return m_context; }
    private:
        void* m_context{ nullptr };
    };

}
