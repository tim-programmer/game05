#pragma once

#include <memory>
#include <string_view>

#include "xhtml_element.h"
#include "xhtml_document.h"

namespace xhtml {

    class document 
    {
    public:
        ~document() = default;
        void add_element(element_ptr e) { m_elements.emplace_back(std::move(e)); }
    private:
        std::vector<element_ptr> m_elements;
    };

    using document_ptr = std::shared_ptr<document>;

}
