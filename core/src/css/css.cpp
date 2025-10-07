#include <ranges>

#include <spdlog/spdlog.h>

#include "css.h"

namespace css {

    std::optional<selector_specicifity> style_rule::match_by(selector_type id, std::string_view name, std::string_view value) const
    {
        return compound_selector::match_by(m_selectors, id, name, value);
    }

    rule_ptr stylesheet::match_by(selector_type id, std::string_view name, std::string_view value) const
    {
        selector_specicifity spec{ 0, 0, 0 };
        rule_ptr result{ };
        for(const auto& r : m_rules) {
            const auto matched = r->match_by(id, name, value);
            if(matched.has_value()) {
                if(matched.value() > spec) {
                    //r->merge(p);
                    spec = matched.value();
                    result = r;
                    spdlog::debug("matched rule");
                }
            }
        }
        return result;
    }

    // void style_rule::merge(property& pl) const
    // {
    //     pl.merge(m_property);
    // }

    // void stylesheet::match(property& p, const xhtml::element* e) const
    // {
    //     selector_specicifity spec{ 0, 0, 0};
    //     for(const auto& r : m_rules) {
    //         if(r->match(e)) {
    //             if(r->specificity() > spec) {
    //                 r->merge(p);
    //                 spec = r->specificity();
    //             }
    //         }
    //     }
    // }

    // void stylesheet::match_attribute(property& p, std::string_view attr_name, std::string_view attr_value)
    // {
    //     selector_specicifity spec{ 0, 0, 0};
    //     for(const auto& r : m_rules) {
    //         if(r->match_attribute(attr_name, attr_value)) {
    //             if(r->specificity() > spec) {
    //                 r->merge(p);
    //                 spec = r->specificity();
    //                 spdlog::debug("matched rule");
    //             }
    //         }
    //     }
    // }

}