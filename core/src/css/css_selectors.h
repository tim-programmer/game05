#pragma once

#include <array>
#include <format>
#include <memory>
#include <vector>

#include "core_util.h"

#include "xhtml/xhtml_element.h"

namespace css {

    using selector_specicifity = std::array<int, 3>;
    
    class selector;
    using selector_ptr = std::shared_ptr<selector>;
    class compound_selector;
    using compound_selector_ptr = std::shared_ptr<compound_selector>;
    using selector_list = std::vector<compound_selector>;

    enum class selector_type { sNone, sUniversal, sTag, sId, sClass, sAttrib, sPseudo, sCombinator };
    enum class selector_attr_match {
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
     enum class selector_combinator { none, child /* + */, descendent /* ws */, next /* + */, subsequent /* ~ */ };

    // virtual base class, i.e. interface for all selectors.
    class selector
    {
    public:
        enum class case_sense {
            sensitive,
            insensitive,
        };
        explicit selector(selector_type t, std::string name = {}, std::string_view value = {}) 
            : m_type(t)
            , m_name(name)
            , m_value(value) {}
        explicit selector(std::string_view attr_name, selector_attr_match match, std::string_view attr_value) 
            : m_type(selector_type::sAttrib)
            , m_name(attr_name)
            , m_value(attr_value)
            , m_attr_match(match) 
        {}
        explicit selector(selector_combinator comb) : m_type(selector_type::sCombinator), m_combinator(comb) {}
        virtual ~selector() = default;
        void set_case_sensitivity(case_sense sense = case_sense::sensitive) { m_case_sense = sense; }
        bool match(const xhtml::element* e) const noexcept;
        void set_location(const core::code_location& loc) { m_location = loc; }
        core::code_location location() const { return m_location; }
        selector_type type_id() const noexcept { return m_type; }
        const std::string& name() const noexcept { return m_name; }
        std::string to_string() const;
    private:
        core::code_location m_location;
        selector_type m_type{ selector_type::sNone };
        std::string m_name;
        std::string m_value;
        selector_attr_match m_attr_match{ selector_attr_match::none };
        case_sense m_case_sense{ case_sense::sensitive };
        selector_combinator m_combinator{ selector_combinator::none };
    };

    /**
     * Compound selectors must match all the selectors contained within 
     * to be considered a match.
     */
    class compound_selector
    {
    public:
        using iterator = std::vector<selector_ptr>::iterator;
        using const_iterator = std::vector<selector_ptr>::const_iterator;

        compound_selector() = default;
        void clear() noexcept { m_selectors.clear(); } 
        template<typename... Args> constexpr void emplace_back(Args&&... args) { m_selectors.emplace_back(std::forward<Args>(args)...); }
        template<typename _InputIterator, typename = std::_RequireInputIter<_InputIterator>>
        constexpr void insert(iterator position, _InputIterator first, _InputIterator last) { m_selectors.insert(position, first, last); }
        constexpr bool empty() const noexcept { return m_selectors.empty(); }
        constexpr iterator begin() noexcept { return m_selectors.begin(); }
        constexpr iterator end() noexcept { return m_selectors.end(); }
        constexpr const_iterator begin() const noexcept { return m_selectors.begin(); }
        constexpr const_iterator end() const noexcept { return m_selectors.end(); }
        constexpr const_iterator cbegin() const noexcept { return m_selectors.cbegin(); }
        constexpr const_iterator cend() const noexcept { return m_selectors.cend(); }
        constexpr std::size_t size() const noexcept { return m_selectors.size(); }
        constexpr const selector_ptr& front() const noexcept { return m_selectors.front(); }
        constexpr const selector_ptr& back() const noexcept { return m_selectors.back(); }
        void calculate_specicifity() noexcept;
        constexpr const selector_specicifity& specicifity() const noexcept { return m_specicifity; }
        constexpr bool match_by(selector_type id, std::string_view name, std::string_view value) const;
        /**
         * @brief This is a pretty basic matching function, given a list of selectors it attempts
         *  to match the input to the selector type and string value. Doesn't work with combinators 
         *  at all since we aren't passing in a full document. 
         */
        static std::optional<selector_specicifity> match_by(const selector_list& selectors, selector_type id, std::string_view name, std::string_view value = {});
    private:
        std::vector<selector_ptr> m_selectors;
        selector_specicifity m_specicifity;
    };

    bool operator>(const selector_specicifity& lhs, const selector_specicifity& rhs);

}
