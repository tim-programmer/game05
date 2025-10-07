#pragma once

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "xhtml/xhtml_element.h"
#include "css_property.h"
#include "css_selectors.h"

namespace css {

    class stylesheet;
    using stylesheet_ptr = std::shared_ptr<stylesheet>;

    class rule {
    public:
        enum class type {
            style_rule,
            charset_rule,
            media_rule,
            import_rule,
            fontface_rule,
            keyframe_rule,
            page_rule,
            margin_rule,
            namespace_rule,
            grouping_rule,
            supports_rule,
            counter_rule,
            fontfeature_values_rule,
        };
        rule() = default;
        virtual ~rule() = default;
        virtual std::string get_type_str() const noexcept = 0;
        virtual type get_type() const noexcept = 0;
        // virtual bool match(const xhtml::element* e) const = 0;
        // virtual bool match_attribute(std::string_view attr_name, std::string_view attr_value) const = 0;
        virtual void merge(property&) const {}
        virtual std::optional<selector_specicifity> match_by(selector_type id, std::string_view name, std::string_view value) const = 0;
        void setProperties(const property_list& pl) { m_property = pl; }
        constexpr const property_list& getProperties() const noexcept { return m_property; }
    private:
        property_list m_property;
    };
    using rule_ptr = std::shared_ptr<rule>;
    using rule_list = std::vector<rule_ptr>;

    class style_rule final : public rule
    {
    public:
        style_rule() = default;
        ~style_rule() = default;
        std::string get_type_str() const noexcept override { return "style"; }
        type get_type() const noexcept override { return type::style_rule; }
        bool computed() const { return m_computed; }
        bool readonly() const { return m_readonly; }
        void setSelectors(const selector_list& selectors) { m_selectors = selectors; }
        // bool match(const xhtml::element* e) const;
        // bool match_attribute(std::string_view attr_name, std::string_view attr_value) const;
        //void merge(property& pl) const override;
        std::optional<selector_specicifity> match_by(selector_type id, std::string_view name, std::string_view value) const override;
    private:
        bool m_computed{ false };
        bool m_readonly{ false };
        selector_list m_selectors;
        // stylesheet* m_parent_stylesheet;
    };

    class stylesheet {
    public:
        stylesheet(std::string_view title = "") : m_title(title) {}
        std::string type() const { return "text/css"; }
        const std::string& title() const { return m_title; }
        void add_rule(rule_ptr r) { m_rules.emplace_back(r); }
        // void match(property& p, const xhtml::element* e) const;
        // void match_attribute(property& p, std::string_view attr_name, std::string_view attr_value);
        rule_ptr match_by(selector_type id, std::string_view name, std::string_view value = { }) const;
    private:
        std::string m_title;
        // std::string m_href;
        // ??? m_owner_node;
        // stylesheet* m_parent;
        rule_list m_rules;
    };
}
