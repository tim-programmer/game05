#pragma once

#include <spdlog/spdlog.h>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <variant>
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
        virtual void set_selector(selector_list sp) { m_selector = sp; }
        virtual bool match(const xhtml::element* e) const;
        virtual bool match_attribute(std::string_view attr_name, std::string_view attr_value) const;
        virtual void merge(property&) const {}
        void calculate_specificity();
        const selector_specificity& specificity() const noexcept { return m_specifity; }
    private:
        selector_list m_selector;
        selector_specificity m_specifity;
        //rule* m_parent;
        // std::string m_css_text;
    };
    using rule_ptr = std::shared_ptr<rule>;
    using rule_list = std::vector<rule_ptr>;

    class style_rule final : public rule {
    public:
        style_rule() = default;
        ~style_rule() = default;
        std::string get_type_str() const noexcept override { return "style"; }
        type get_type() const noexcept override { return type::style_rule; }
        bool computed() const { return m_computed; }
        bool readonly() const { return m_readonly; }
        void set_properties(const property& pl) { m_property = pl; }
        void merge(property& pl) const override;
    private:
        bool m_computed{ false };
        bool m_readonly{ false };
        // std::vector<declaration_ptr> m_decls;
        property m_property;
        // stylesheet* m_parent_stylesheet;
    };

    class namespace_rule final : public rule {
    public:
        namespace_rule() = default;
        ~namespace_rule() = default;
        std::string get_type_str() const noexcept override { return "namespace"; }
        type get_type() const noexcept override { return type::namespace_rule; }
        const std::string prefix() const noexcept { return m_prefix; }
        const std::string uri() const noexcept { return m_uri; }
    private:
        std::string m_prefix;
        std::string m_uri;
    };

    class stylesheet {
    public:
        stylesheet(std::string_view title = "") : m_title(title) {}
        std::string type() const { return "text/css"; }
        const std::string& title() const { return m_title; }
        void add_rule(rule_ptr r) { m_rules.emplace_back(r); }
        void match(property& p, const xhtml::element* e) const;
        void match_attribute(property& p, std::string_view attr_name, std::string_view attr_value);
    private:
        std::string m_title;
        // std::string m_href;
        // ??? m_owner_node;
        // stylesheet* m_parent;
        rule_list m_rules;
    };
}
