#pragma once

#include "events.h"

namespace core {

    class layer
    {
    public:
        explicit layer(std::string_view name) : m_name(name) { }
        virtual ~layer() = default;

        virtual bool onEvent(const core::event&, bool) { return false; }
        virtual void onUpdate(double) {}
        virtual void onRender() {}
        virtual void onResize(int, int) {}
        
        const std::string& name() const { return m_name; }
    private:
        std::string m_name;
    };

    using layer_ptr = std::unique_ptr<layer>;
    using layer_list = std::vector<layer_ptr>;

}
