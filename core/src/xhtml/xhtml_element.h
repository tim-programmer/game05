#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "xhtml_attribute.h"

namespace xhtml {

    class element {
    public:
        explicit element(std::string_view tag, std::string_view value) : m_tag(tag), m_value(value) {}
        virtual ~element() {}
        const std::string& get_attribute(std::string_view aname) { 
            auto it = m_attributes.find(std::string(aname));
            if(it != m_attributes.cend()) {
                return it->second.m_value;
            }
            const static thread_local std::string empty;
            return empty;
         }
        void add_attribute(const attribute& a) {
            m_attributes.emplace(a.m_name, a);
        }
    private:
        std::string m_tag;
        std::string m_value;
        attribute_map m_attributes;
    };

    using element_ptr = std::shared_ptr<element>;

}