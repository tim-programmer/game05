#include <ranges>

#include <spdlog/spdlog.h>

#include "css.h"

namespace css {

    bool rule::match(const xhtml::element* e) const
    {
        bool result{ false };
        for(const auto& psel : m_selector) {
            result |= psel->match(e);
        }
        return result;
    }

    bool rule::match_attribute(std::string_view attr_name, std::string_view attr_value) const
    {
        bool result{ false };
        for(const auto& psel : m_selector) {
            result |= psel->match_attribute(attr_name, attr_value);
        }
        return result;
    }

    void rule::calculate_specificity() 
    { 
        m_specifity = {0, 0, 0};
        for(auto& psel : m_selector) {
            psel->calculate_specificity(); 
            for(size_t n = 0; n != 3; ++n) {
                m_specifity[n] += psel->specificity()[n];
            }
        }
    }

    void style_rule::merge(property& pl) const
    {
        pl.merge(m_property);
    }

    static inline bool operator>(const selector_specificity& lhs, const selector_specificity& rhs)
    {
        if(lhs[0] > rhs[0]) {
            return true;
        } else if(lhs[0] < rhs[0]) {
            return false;
        } else {
            if(lhs[1] > rhs[1]) {
                return true;
            } else if(lhs[1] < rhs[1]) {
                return false;
            } else {
                if(lhs[2] > rhs[2]) {
                    return true;
                } else if(lhs[2] < rhs[2]) {
                    return false;
                }
            }
        }
        // They are equal in specificity.
        return true;
    }

    void stylesheet::match(property& p, const xhtml::element* e) const
    {
        selector_specificity spec{ 0, 0, 0};
        for(const auto& r : m_rules) {
            if(r->match(e)) {
                if(r->specificity() > spec) {
                    r->merge(p);
                    spec = r->specificity();
                }
            }
        }
    }

    void stylesheet::match_attribute(property& p, std::string_view attr_name, std::string_view attr_value)
    {
        selector_specificity spec{ 0, 0, 0};
        for(const auto& r : m_rules) {
            if(r->match_attribute(attr_name, attr_value)) {
                if(r->specificity() > spec) {
                    r->merge(p);
                    spec = r->specificity();
                    spdlog::debug("matched rule");
                }
            }
        }
    }

}