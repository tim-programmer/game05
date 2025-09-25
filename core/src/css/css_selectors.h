#pragma once

#include <array>
#include <format>
#include <memory>
#include <vector>

#include "core_util.h"

#include "xhtml/xhtml_element.h"
#include "css_qualified_name.h"

namespace css {

    using selector_specificity = std::array<int, 3>;

    class selector;
    using selector_ptr = std::shared_ptr<selector>;

    // virtual base class, i.e. interface for all selectors.
    class selector {
    public:
        selector() = default;
        virtual ~selector() = default;
        const selector_specificity& specificity() const noexcept { return m_specificity; }
        virtual void calculate_specificity() = 0;
        virtual bool match(const xhtml::element* e) const noexcept = 0;
        virtual bool match_tag(std::string_view tag_name) const noexcept = 0;
        virtual bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept = 0;
        virtual std::string to_string() const = 0;
        virtual void add_selector(selector_ptr) = 0;
    protected:
        void set_specificity(int a, int b, int c) { m_specificity[0] = a; m_specificity[1] = b; m_specificity[2] = c; }
    private:
        selector_specificity m_specificity{ 0, 0, 0 };
    };
    using selector_list = std::vector<selector_ptr>;

    /**
     * A simple selector is a single condition on an element. A type selector, 
     * universal selector, attribute selector, class selector, ID selector, 
     * or pseudo-class is a simple selector. (It is represented by <simple-selector> 
     * in the selectors grammar.) A given element is said to match a simple selector 
     * when that simple selector, as defined in this specification and in 
     * accordance with the document language, accurately describes the element.
     */
    class simple_selector : public selector {
    public:
        simple_selector() = default;
        virtual ~simple_selector() = default;
        void add_selector(selector_ptr) override { log_throw("simple selectors don't support adding selectors."); };
    private:
    };
    using simple_selector_ptr = std::shared_ptr<simple_selector>;

    /** A type selector is the name of a document language element type, 
     * and represents an instance of that element type in the document tree. 
     */
    class type_selector final : public simple_selector {
    public:
        type_selector() = default;
        ~type_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
        void set_qn(const qualified_name& qn) { m_type = qn; }
    private:
        qualified_name m_type;
    };

    /**
     * 
     */
    class universal_selector final : public simple_selector {
    public:
        universal_selector() = default;
        ~universal_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override { 
            return std::format("{}{}*", m_namespace, m_has_namespace ? "|" : "" );
        }
        void set_namespace(const std::string& ns) { m_namespace = ns; m_has_namespace = true; }
    private:
        bool m_has_namespace{ false };
        std::string m_namespace;
    };

    /**
     * Selectors allow the representation of an element’s attributes. When a selector 
     * is used as an expression to match against an element, an attribute selector 
     * must be considered to match an element if that element has an attribute 
     * that matches the attribute represented by the attribute selector.
     */
    class attribute_selector final : public simple_selector {
    public:
        enum class matcher {
            none,       // [att]            Represents an element with the att attribute, whatever the value of the attribute.
            exact,      // [att=val]        Represents an element with the att attribute whose value is exactly "val". 
            include,    // [att~=val]       Represents an element with the att attribute whose value is a whitespace-separated 
                        //                  list of words, one of which is exactly "val". If "val" contains whitespace, it will 
                        //                  never represent anything (since the words are separated by spaces). Also if "val" 
                        //                  is the empty string, it will never represent anything. 
            dash,       // [att|=val]       Represents an element with the att attribute, its value either being exactly "val" 
                        //                  or beginning with "val" immediately followed by "-" (U+002D). This is primarily 
                        //                  intended to allow language subcode matches (e.g., the hreflang attribute on the 
                        //                  a element in HTML) as described in BCP 47 ([BCP47]) or its successor. For lang 
                        //                  (or xml:lang) language subcode matching, please see the :lang() pseudo-class. 
            prefix,     // [att^=val]       Represents an element with the att attribute whose value begins with the 
                        //                  prefix "val". If "val" is the empty string then the selector does not represent anything. 
            suffix,     // [att$=val]       Represents an element with the att attribute whose value ends with the suffix 
                        //                  "val". If "val" is the empty string then the selector does not represent anything.
            substring,  // [att*=val]       Represents an element with the att attribute whose value contains at least one 
                        //                  instance of the substring "val". If "val" is the empty string then the selector 
                        //                  does not represent anything. 
        };
        enum class case_sense {
            sensitive,
            insensitive,
        };
        attribute_selector() = default;
        ~attribute_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
        void set_attribute_name(const qualified_name& name) { m_attribute = name; }
        void set_matcher(matcher m) { m_match = m; }
        void set_case_sensitivity(case_sense sense) { m_case_sense = sense; }
        void add_value(std::string_view value) { m_value_list.emplace_back(value); }
    private:
        qualified_name m_attribute;
        std::vector<std::string> m_value_list;
        matcher m_match{ matcher::none };
        case_sense m_case_sense{ case_sense::sensitive };
    };

    class id_selector final : public simple_selector {
    public:
        explicit id_selector(std::string_view id) : m_id_name(id) {}
        ~id_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override { return "#" + m_id_name; }
    private:
        std::string m_id_name;
    };

    class class_selector final : public simple_selector {
    public:
        explicit class_selector(std::string_view cn) : m_class_name(cn) {}
        ~class_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override { return "." + m_class_name; }
    private:
        std::string m_class_name;
    };

    class pseudo_class_selector final : public simple_selector {
    public:
        explicit pseudo_class_selector(std::string_view pcname) : m_pseudo_class_name(pcname) {}
        ~pseudo_class_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
    private:
        std::string m_pseudo_class_name;
    };

    class pseudo_element_selector final : public simple_selector {
    public:
        explicit pseudo_element_selector(std::string_view name) : m_pseudo_element_name(name) {}
        ~pseudo_element_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
    private:
        std::string m_pseudo_element_name;
    };

    class combinator final : public selector {
    public: 
        enum class value { none, child, descendent, next, subsequent, column };
        explicit combinator(value v) : m_value(v) {}
        ~combinator() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override {}
        value get_value() const noexcept { return m_value; }
        std::string to_string() const override;
        void add_selector(selector_ptr) override {/** does nothing */}
    private:
        value m_value{ value::none };
    };

    /**
     * A pseudo-compound selector is a pseudo-element selector, optionally followed 
     * by additional pseudo-class selectors, and optionally preceded by a compound 
     * selector or another pseudo-compound selector, without any combinators. 
     * (A pseudo-compound selector is represented by <pseudo-compound-selector> 
     * in the selectors grammar.) A pseudo-element matches a pseudo-compound selector
     * when it has the specified pseudo-element name, matches the additional conditions 
     * represented by any pseudo-classes, and has an originating element represented by 
     * the adjacent preceding selector. If there is no adjacent preceding selector, 
     * the universal selector is assumed. (For example, .foo ::before is equivalent 
     * to .foo *::before, and distinct from .foo::before.)
     */
    class pseudo_compound_selector final : public selector {
    public:
        pseudo_compound_selector() = default;
        ~pseudo_compound_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
        void add_selector(selector_ptr psel) override {
            if(!m_pelement_selector) {
                m_pelement_selector = psel;
            } else {
                m_pclass_selector_list.emplace_back(psel);
            }
        };
    private:
        qualified_name m_name;
        selector_ptr m_pelement_selector;
        selector_list m_pclass_selector_list;
    };

    /**
     * A compound selector is a sequence of simple selectors that are not separated by a 
     * combinator, and represents a set of simultaneous conditions on a single element. 
     * If it contains a type selector or universal selector, that selector must come 
     * first in the sequence. Only one type selector or universal selector is allowed 
     * in the sequence. (A compound selector is represented by <compound-selector> in 
     * the selectors grammar.) A given element is said to match a compound selector 
     * when it matches all simple selectors in the compound selector.
     */
    class compound_selector final : public selector {
    public:
        compound_selector() = default;
        ~compound_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
        void add_selector(selector_ptr psel) override { m_selectors.emplace_back(psel); }
    private:
        std::vector<selector_ptr> m_selectors;
    };

    /**
     * A complex selector is a sequence of one or more compound selectors and/or pseudo-compound 
     * selectors, with compound selectors separated by combinators. It represents a set of 
     * simultaneous conditions on a set of elements in the particular relationships described 
     * by its combinators. (Complex selectors are represented by <complex-selector> 
     * in the selectors grammar.) A given element or pseudo-element is said to match 
     * a complex selector when it matches the final compound/pseudo-compound selector 
     * in the sequence, and every preceding unit of the sequence also matches an element or 
     * pseudo-element, with the correct relationship between consecutive units as expressed 
     * by the combinators separating them (or, for pseudo-compound selectors, the correct 
     * originating element relationship).
     */
    class complex_selector final : public selector {
    public:
        complex_selector() = default;
        ~complex_selector() = default;
        bool match(const xhtml::element* e) const noexcept override;
        bool match_tag(std::string_view tag_name) const noexcept override;
        bool match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept override;
        void calculate_specificity() override;
        std::string to_string() const override;
        void add_selector(selector_ptr psel) override { m_selectors.emplace_back(psel); }
    private:
        selector_list m_selectors;
    };

}
