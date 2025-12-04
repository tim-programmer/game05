#include <gtest/gtest.h>

#include "css_selectors.h"

namespace css {

    void compound_selector::calculate_specicifity() noexcept
    {
        std::fill(m_specicifity.begin(), m_specicifity.end(), 0);

        for(auto& s : m_selectors) {
            switch(s->type_id()) {
                case selector_type::sNone:          break;
                case selector_type::sUniversal:     break;
                case selector_type::sCombinator:    break;
                case selector_type::sTag:           ++m_specicifity[2]; break;
                case selector_type::sClass:         ++m_specicifity[1]; break;
                case selector_type::sAttrib:        ++m_specicifity[1]; break;
                case selector_type::sPseudo:        ++m_specicifity[1]; break;
                case selector_type::sId:            ++m_specicifity[0]; break;
            }
        }
    }

    constexpr bool compound_selector::match_by(selector_type id, std::string_view name, std::string_view value) const
    {
        for(const auto& sp : m_selectors) {
            if(sp->type_id() == selector_type::sNone) {
                log_throw("Unexpected none type selector while trying to match expression. {}", name);
            } else if(sp->type_id() == selector_type::sCombinator || sp->type_id() == selector_type::sAttrib) {
                return false;
            } else if(sp->type_id() == id) {
                if(id == selector_type::sPseudo) {
                    // special handling....
                    if(value != sp->name()) {
                        return false;
                    }
                } else {
                    if(name != sp->name()) {
                        return false;
                    }
                }
            } else {
                return false;
            }
        }
        return true;
    }

    std::optional<selector_specicifity> compound_selector::match_by(const selector_list& selectors, selector_type id, std::string_view name, std::string_view value)
    {
        for(const auto& cs : selectors) {
            if(cs.match_by(id, name, value)) {
                return cs.m_specicifity;
            }
        }
        return{ };
    }

    bool selector::match(const xhtml::element*) const noexcept
    {
        // if(m_type == selector_type::sUniversal || (m_type == selector_type::sTag && m_name == e->tag_name)) {
        //     return true;
        // }
        return false;
    }

    // bool selector::match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept
    // {
    //     if(m_type == selector_type::sAttrib && m_name == attr_name) {
    //         if(m_attr_match == selector_attr_match::none) {
    //             return true;
    //         } else if(m_attr_match == selector_attr_match::exact && m_value == attr_value) {
    //             return true;
    //         } else if(m_attr_match == selector_attr_match::include) {
    //             if(attr_value.find(m_value) != std::string::npos) {
    //                 return true;
    //             }
    //             // auto strs = core::split_string(m_value);
    //             // for(const auto& str : strs) {
    //             //     if(attr_value == str) {
    //             //         return true;
    //             //     }
    //             // }
    //         } else if(m_attr_match == selector_attr_match::dash) {
    //             if(m_value == attr_value) {
    //                 return true;
    //             } else if(attr_value.size() > m_value.size() 
    //                 && (attr_value.substr(0, m_value.size()) == m_value) && attr_value[m_value.size()] == '-') {
    //                 return true;
    //             }
    //         } else if(m_attr_match == selector_attr_match::prefix) {
    //             if(attr_value.size() > m_value.size() && (attr_value.substr(0, m_value.size()) == m_value)) {
    //                 return true;
    //             }
    //         } else if(m_attr_match == selector_attr_match::suffix) {
    //             if(attr_value.size() > m_value.size() && (attr_value.substr(attr_value.size() - m_value.size()) == m_value)) {
    //                 return true;
    //             }
    //         } else if(m_attr_match == selector_attr_match::substring) {
    //             if(attr_value.find(m_value) != std::string::npos) {
    //                 return true;
    //             }
    //         }
    //     }
    //     return false;
    // }

    std::string selector::to_string() const
    {
        switch(m_type) {
            case selector_type::sNone:          return "<<unknown>>";
            case selector_type::sUniversal:     return "*";
            case selector_type::sTag:           return fmt::format("{}", m_name);
            case selector_type::sClass:         return fmt::format(".{}", m_name);
            case selector_type::sAttrib:
                switch(m_attr_match) {
                    case selector_attr_match::none:     return fmt::format("[{}]", m_name);
                    case selector_attr_match::exact:    return fmt::format("[{}={}]", m_name, m_value);
                    case selector_attr_match::include:  return fmt::format("[{}~={}]", m_name, m_value);
                    case selector_attr_match::dash:     return fmt::format("[{}|={}]", m_name, m_value);
                    case selector_attr_match::prefix:   return fmt::format("[{}^={}]", m_name, m_value);
                    case selector_attr_match::suffix:   return fmt::format("[{}$={}]", m_name, m_value);
                    case selector_attr_match::substring:return fmt::format("[{}*={}]", m_name, m_value);
                }
            break;
            case selector_type::sPseudo:        return fmt::format(":{}", m_name);
            case selector_type::sId:            return fmt::format("#{}", m_name);
            case selector_type::sCombinator:
                switch(m_combinator) {
                    case selector_combinator::none:         return "<<unknown>>";
                    case selector_combinator::child:        return ">";
                    case selector_combinator::descendent:   return " ";
                    case selector_combinator::next:         return "+";
                    case selector_combinator::subsequent:   return "~";
                }
            return fmt::format("{}", m_name);
        }
        return "<<unknown>>";
    }

    bool operator>(const selector_specicifity& lhs, const selector_specicifity& rhs)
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

}

TEST(specicifity_test, ordering)
{
    struct test_set{ css::selector_specicifity s1; css::selector_specicifity s2; bool expected; };
    std::vector<test_set> tests{
        { { 0, 0, 1 }, { 0, 0, 0 }, true },
        { { 0, 1, 0 }, { 0, 0, 0 }, true },
        { { 1, 0, 0 }, { 0, 0, 0 }, true },

        { { 0, 0, 2 }, { 0, 0, 1 }, true },
        { { 0, 1, 0 }, { 0, 0, 1 }, true },
        { { 1, 0, 0 }, { 0, 1, 0 }, true },

        { { 4, 4, 4 }, { 4, 4, 3 }, true },

        { { 1, 4, 4 }, { 2, 10, 10 }, false },
    };
    for(const auto& t : tests) {
        EXPECT_EQ( t.s1 > t.s2, t.expected);
    }
}