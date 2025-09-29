#include <ranges>

#include <spdlog/spdlog.h>

#include "css.h"

namespace css {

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