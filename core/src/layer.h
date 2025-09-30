#pragma once

#include "events.h"

namespace core {

    class layer
    {
    public:
        virtual ~layer() = default;

        virtual void onEvent(const core::event&) {}
        virtual void onUpdate(double) {}
        virtual void onRender() {}
    };

    using layer_ptr = std::unique_ptr<layer>;
    using layer_list = std::vector<layer_ptr>;

}
