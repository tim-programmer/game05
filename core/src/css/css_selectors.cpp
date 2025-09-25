#include "css_selectors.h"

namespace css {

    bool type_selector::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool type_selector::match_attribute(std::string_view, std::string_view) const noexcept
    {
        // XXX
        return false;
    }

    bool type_selector::match_tag(std::string_view tag_name) const noexcept
    {
        return tag_name == this->m_type.qn();
    }
    
    void type_selector::calculate_specificity()
    {
        set_specificity(0, 0, 1);
    }

    std::string type_selector::to_string() const
    {
        return std::format(
            "{}{}{}",
            m_type.has_namespace() ? m_type.ns() : "",
            m_type.has_namespace() ? "|" : "",
            m_type.qn()
        );
    }

    bool universal_selector::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool universal_selector::match_tag(std::string_view) const noexcept
    {
        // universal selector matches any tag
        return true;
    }

    bool universal_selector::match_attribute(std::string_view, std::string_view) const noexcept 
    {
        // XXX
        return false;
    }
    
    void universal_selector::calculate_specificity()
    {
        // no specificity, so default of all-zeroes is okay.
    }

    bool attribute_selector::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool attribute_selector::match_tag(std::string_view) const noexcept
    {
        // XXX
        return false;
    }

    bool attribute_selector::match_attribute(std::string_view, std::string_view) const noexcept
    {
        // XXX
        return false;
    }
    
    void attribute_selector::calculate_specificity()
    {
        set_specificity(0, 1, 0);
    }

    std::string attribute_selector::to_string() const
    {
        std::string result = "[" + m_attribute.to_string();
        switch(m_match) {
            case matcher::exact:          result += "="; break;
            case matcher::include:        result += "~"; break;
            case matcher::dash:           result += "|"; break;
            case matcher::prefix:         result += "^"; break;
            case matcher::suffix:         result += "$"; break;
            case matcher::substring:      result += "*"; break;
            case matcher::none:
            default: break;
        }
        auto it = m_value_list.cbegin();
        if(m_value_list.size() > 0) {
            result += m_value_list.front();
            ++it;
        }
        for(; it != m_value_list.cend(); ++it) {
            result += "," + *it;
        }
        if(m_case_sense == case_sense::insensitive) {
            result += " i";
        }
        return result + "]";
    }

    bool id_selector::match(const xhtml::element*) const noexcept
    {
        // auto& classes = e->get_attribute("id");
        // for(auto& cls : classes) {
        //     if(cls == m_id_name) {
        //         return true;
        //     }
        // }
        return false;
    }

    bool id_selector::match_tag(std::string_view) const noexcept
    {
        return false;
    }

    bool id_selector::match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept
    {
        if(attr_name == "id" && attr_value == m_id_name) {
            return true;
        }
        return false;
    }

    void id_selector::calculate_specificity()
    {
        set_specificity(1, 0, 0);
    }

    bool class_selector::match(const xhtml::element*) const noexcept
    {
        // auto& classes = e->get_attribute("class");
        // for(auto& cls : classes) {
        //     if(cls == m_class_name) {
        //         return true;
        //     }
        // }
        return false;
    }

    bool class_selector::match_tag(std::string_view) const noexcept
    {
        return false;
    }

    bool class_selector::match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept
    {
        if(attr_name == "class" && attr_value == m_class_name) {
            return true;
        }
        return false;
    }

    void class_selector::calculate_specificity()
    {
        set_specificity(0, 1, 0);
    }

    bool pseudo_class_selector::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool pseudo_class_selector::match_tag(std::string_view) const noexcept
    {
        return false;
    }

    bool pseudo_class_selector::match_attribute(std::string_view, std::string_view) const noexcept
    {
        // XXX
        return false;
    }

    void pseudo_class_selector::calculate_specificity()
    {
        set_specificity(0, 1, 0);
    }

    std::string pseudo_class_selector::to_string() const
    {
        return ":" + m_pseudo_class_name;
    }

    bool pseudo_element_selector::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool pseudo_element_selector::match_tag(std::string_view) const noexcept
    {
        return false;
    }

    bool pseudo_element_selector::match_attribute(std::string_view, std::string_view) const noexcept
    {
        return false;
    }

    void pseudo_element_selector::calculate_specificity()
    {
        set_specificity(0, 0, 1);
    }

    std::string pseudo_element_selector::to_string() const
    {
        return std::format("::{}", m_pseudo_element_name);
    }

    bool combinator::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool combinator::match_tag(std::string_view) const noexcept
    {
        return false;
    }

    bool combinator::match_attribute(std::string_view, std::string_view) const noexcept
    {
        return false;
    }

    std::string combinator::to_string() const
    {
        switch(m_value) {
            case value::none:           return "";
            case value::child:          return ">";
            case value::descendent:     return " ";
            case value::next:           return "+";
            case value::subsequent:     return "~";
            case value::column:         return "||";
        }
        return "";
    }

    bool pseudo_compound_selector::match(const xhtml::element*) const noexcept
    {
        // XXX
        return false;
    }

    bool pseudo_compound_selector::match_tag(std::string_view) const noexcept
    {
        return false;
    }

    bool pseudo_compound_selector::match_attribute(std::string_view, std::string_view) const noexcept
    {
        // XXX
        return false;
    }

    void pseudo_compound_selector::calculate_specificity()
    {
        int a = 0, b = 0, c = 0;
        if(m_pelement_selector) {
            m_pelement_selector->calculate_specificity();
            const auto& spc = m_pelement_selector->specificity();
            a = spc[0];
            b = spc[1];
            c = spc[2];
        }
        for(const auto& psel : m_pclass_selector_list) {
            psel->calculate_specificity();
            const auto& spc = psel->specificity();
            a += spc[0];
            b += spc[1];
            c += spc[2];
        }
        set_specificity(a, b, c);
    }

    std::string pseudo_compound_selector::to_string() const
    {
        std::string result{ 
            std::format("compound({}) {}+{} children :", m_name.to_string(), m_pelement_selector ? "1" : "0" , this->m_pclass_selector_list.size())
        };
        if(m_pelement_selector) {
            result = m_pelement_selector->to_string();
        }
        for(const auto& psel : m_pclass_selector_list) {
            result += " " + psel->to_string();
        }
        return result;
    }

    bool compound_selector::match(const xhtml::element* e) const noexcept
    {
        bool match_all = true;
        for(auto& s : m_selectors) {
            match_all = match_all && s->match(e);
        }
        return match_all;
    }

    bool compound_selector::match_tag(std::string_view tag_name) const noexcept
    {
        bool match_all = true;
        for(auto& s : m_selectors) {
            match_all = match_all && s->match_tag(tag_name);
        }
        return match_all;
    }

    bool compound_selector::match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept
    {
        bool match_all = true;
        for(auto& s : m_selectors) {
            match_all = match_all && s->match_attribute(attr_name, attr_value);
        }
        return match_all;
    }

    void compound_selector::calculate_specificity()
    {
        int a = 0, b = 0, c = 0;
        for(const auto& psel : m_selectors) {
            psel->calculate_specificity();
            const auto& spc = psel->specificity();
            a += spc[0];
            b += spc[1];
            c += spc[2];
        }
        set_specificity(a, b, c);
    }

    std::string compound_selector::to_string() const
    {
        std::string result{ std::format("compound {} children :", m_selectors.size()) };
        for(const auto& psel : m_selectors) {
            result += " " + psel->to_string();
        }
        return result;
    }

    bool complex_selector::match(const xhtml::element* e) const noexcept
    {
        bool match_any = false;
        for(auto& s : m_selectors) {
            match_any = match_any || s->match(e);
        }
        return match_any;
    }

    bool complex_selector::match_tag(std::string_view tag_name) const noexcept
    {
        bool match_any = false;
        for(auto& s : m_selectors) {
            match_any = match_any || s->match_tag(tag_name);
        }
        return match_any;
    }

    bool complex_selector::match_attribute(std::string_view attr_name, std::string_view attr_value) const noexcept
    {
        bool match_any = false;
        for(auto& s : m_selectors) {
            match_any = match_any || s->match_attribute(attr_name, attr_value);
        }
        return match_any;
    }

    void complex_selector::calculate_specificity()
    {
        int a = 0, b = 0, c = 0;
        for(const auto& psel : m_selectors) {
            psel->calculate_specificity();
            const auto& spc = psel->specificity();
            a += spc[0];
            b += spc[1];
            c += spc[2];
        }
        set_specificity(a, b, c);
    }

    std::string complex_selector::to_string() const
    {
        std::string result{ std::format("complex {} children :", m_selectors.size()) };
        for(const auto& psel : m_selectors) {
            result += " " + psel->to_string();
        }
        return result;
    }

}
