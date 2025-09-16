#include <algorithm>
#include <iterator>
#include <optional>
#include <ranges>
#include <stack>
#include <utility>

#include "css_parser.h"

namespace css {

    // forward declarations
    struct css_rule;
    using css_rule_list = std::vector<css_rule>;
    struct css_decl;
    using css_decl_list = std::vector<css_decl>;

    struct css_function;
    using css_function_ptr = std::shared_ptr<css_function>;
    struct css_simple_block;
    using css_simple_block_ptr = std::shared_ptr<css_simple_block>;

    using component_value = std::variant<css_token_ptr, css_function_ptr, css_simple_block_ptr>;
    using css_component_value_list = std::vector<component_value>;

    struct css_function {
        std::string name;
        css_component_value_list value;
    };

    struct css_simple_block {
        std::string association;
        css_component_value_list value;
    };

    // // assume first token is the name.
    // using css_function = css_component_value_list;
    // // assume first token is the association.
    // using css_simple_block = css_component_value_list;

    enum class css_rule_type {
        none,
        at,
        qualified,
        nested_declaration,
    };

    std::string rule_type_to_string(css_rule_type type)
    {
        switch(type) {
            case css_rule_type::none:               return "invalid";
            case css_rule_type::at:                 return "at(@)";
            case css_rule_type::qualified:          return "qualified";
            case css_rule_type::nested_declaration: return "nested declaration";
        }
        return "unknown (this is a programming bug)";
    }

    struct css_decl {
        std::string name;
        bool important{ false };
        css_component_value_list value;
        std::string to_string(int indent = 0) const {
            std::string value_str;
            for(auto& v : value) {
                value_str += v->to_string() + " ";
            }
            std::string indent_str(static_cast<size_t>(indent), ' ');
            return fmt::format("{}name: {} {}\n{}  values: {}\n", indent_str, name, important ? "!important" : "", indent_str, value_str);
        }
    };

    struct css_rule {
        css_rule_type type{ css_rule_type::none };
        std::string name;
        css_component_value_list prelude;
        css_rule_list children;
        css_decl_list declarations;
        bool is_valid() const { return type != css_rule_type::none; /* Add more criteria here */}
        std::string to_string(int indent = 0) const {
            std::string indent_str(static_cast<size_t>(indent), ' ');
            std::string sprelude;
            for(auto& tok : prelude) {
                sprelude += tok->to_string();
            }
            std::string child_rules;
            if(!children.empty()) {
                child_rules = fmt::format("\n{}Children:\n", indent_str);
                for(auto& child : children) {
                    child_rules += child.to_string(indent + 2);
                }
            }
            std::string decls;
            if(!declarations.empty()) {
                decls = fmt::format("\n{}Declarations:\n", indent_str);
                for(auto& decl : declarations) {
                    decls += decl.to_string(indent + 2);
                }
            }
            return fmt::format("{}name: {}; type: {}, prelude: {}{}{}\n", indent_str, name, rule_type_to_string(type), sprelude, child_rules, decls);
        }
    };

    using css_rule_or_decl = std::variant<css_rule, css_decl_list>;
    using css_rule_or_decl_list = std::vector<css_rule_or_decl>;

    namespace {
        // n.b. obviously not unicode safe
        std::string ascii_str_to_lower(const std::string& s)
        {
            std::string res;
            std::transform(s.begin(), s.end(), std::back_inserter(res), ::tolower);
            return res;
        }
    }

    class parse_helper {
    public:
        explicit parse_helper(const css_token_list& tokens) : m_tokens(tokens) {}

        css_token_ptr next_token() const noexcept
        {
            if(m_index >= m_tokens.size()) {
                static thread_local css_token_ptr css_eof_token = std::make_shared<css_token>(css_token::id::token_eof, 0, 0);
                return css_eof_token;
            }
            auto tok = m_tokens[m_index];
            //spdlog::debug("ntoken: {:r}", *tok);
            return tok;
        }

        bool empty() const noexcept { return next_token()->m_id == css_token::id::token_eof; }

        css_token_ptr consume_token() noexcept
        {
            auto token = next_token();
            ++m_index;
            return token;
        }

        void discard_token() noexcept
        {
            if(!m_tokens.empty()) {
                ++m_index;
            }
        }

        void mark() { m_marked_indicies.emplace(m_index); }
        void restore_mark() { m_index = m_marked_indicies.top(); m_marked_indicies.pop(); }
        void discard_mark() { m_marked_indicies.pop(); }

        // To consume the remnants of a bad declaration from a token stream input, given a bool nested: 
        void consume_bad_declaration(bool nested = false)
        {
            while(true) {
                auto la = next_token();

                if(la->m_id == css_token::id::token_eof || la->m_id == css_token::id::semicolon) {
                    // Discard a token from input, and return nothing.
                    discard_token();
                    return;
                } else if(la->m_id == css_token::id::rbrace) {
                    // If nested is true, return nothing. Otherwise, discard a token.
                    if(nested) {
                        return;
                    } else {
                        discard_token();
                    }
                } else {
                    // Consume a component value from input, and do nothing.
                    consume_component_value();
                }
            }
        }

        bool is_custom_property(const css_component_value_list& prelude) const {
            bool first_token{ true };
            for(auto& p : prelude) {
                if(first_token) {
                    if(p->m_id == css_token::id::ident && p->get_string_utf8().starts_with("--")) {
                        first_token = false;
                    }
                } else {
                    // check for colon as second token.
                    if(p->m_id == css_token::id::colon) {
                        return true;
                    }
                }
            }
            return false;
        }

        // @param[in,out] r The rule to add the consumed block of rules and declarations to.
        // @return false if there were no child rules parsed.
        // @return true if the child rules were parsed and added to the parameter r.
        bool rule_from_block_helper(css_rule& r)
        {
            // Consume a block from input, and let child rules be the result. 
            // If the first item of child rules is a list of declarations, remove it from 
            // child rules and assign it to rule’s declarations. If any remaining items of 
            // child rules are lists of declarations, replace them with nested declarations 
            // rules containing the list as its sole child. Assign child rules to rule’s 
            // child rules.
            auto child_rules = consume_block();
            if(!child_rules.empty()) {
                if(std::holds_alternative<css_decl_list>(child_rules[0])) {
                    r.declarations = std::get<css_decl_list>(child_rules[0]);
                    child_rules.erase(child_rules.cbegin());
                }
                css_rule_list new_child_rules;
                for(auto& child : child_rules) {
                    if(std::holds_alternative<css_decl_list>(child)) {
                        css_rule nested_rule;
                        nested_rule.type = css_rule_type::nested_declaration;
                        nested_rule.declarations = std::get<css_decl_list>(child);
                        new_child_rules.emplace_back(nested_rule);
                    } else {
                        new_child_rules.emplace_back(std::get<css_rule>(child));
                    }
                }
                r.children = new_child_rules;
                return true;
            }
            return false;
        }

        std::optional<css_rule> consume_at_rule(bool nested = false)
        {
            css_rule rule;

            // assert that the next token is an @ token
            if(next_token()->m_id != css_token::id::at) {
                throw parse_error{ "Expected @ token", *next_token() };
            }
            // Consume a token from input, and let rule be a new at-rule with 
            // its name set to the returned token’s value, its prelude initially 
            // set to an empty list, and no declarations or child rules.
            auto token = consume_token();
            rule.type = css_rule_type::at;
            rule.name = token->get_string_utf8();
            while(true) {
                auto la = next_token();

                if(la->m_id == css_token::id::token_eof || la->m_id == css_token::id::semicolon) {
                    // Discard a token from input. If rule is valid in the current context, return it; otherwise return nothing
                    discard_token();
                    if(rule.is_valid()) {
                        return rule;
                    } else {
                        return { };
                    }
                } else if(la->m_id == css_token::id::rbrace) {
                    // if nested is true 
                    //     if rule is valid in the current context, return it, otherwise, return nothing.
                    // otherwise, consume a token and append the result to rule’s prelude.
                    if(nested) {
                        if(rule.is_valid()) {
                            return { rule };
                        } else {
                            return { };
                        }
                    } else {
                        token = consume_token();
                        rule.prelude.emplace_back(token);
                    }
                } else if(la->m_id == css_token::id::lbrace) {
                    // Consume a block from input, and assign the result to rule’s child rules. 
                    // Note: If the result contains lists of declarations, how they’re 
                    // materialized in the CSSOM depends on the rule. Some turn them 
                    // all into nested declarations rules, others will treat them 
                    // all as declarations, and others will treat the first item 
                    // differently from the rest.
                    // @note Currently turning the declaractions into nested declarations.
                    auto child_rules = consume_block();

                    for(auto& child : child_rules) {
                        if(std::holds_alternative<css_decl_list>(child)) {
                            css_rule nested_rule;
                            nested_rule.type = css_rule_type::nested_declaration;
                            nested_rule.declarations = std::get<css_decl_list>(child);
                            rule.children.emplace_back(nested_rule);
                        } else {
                            rule.children.emplace_back(std::get<css_rule>(child));
                        }
                    }

                    if(rule.is_valid()) {
                        return { rule };
                    } else {
                        return { };
                    }
                } else {
                    // Consume a component value from input and append the returned value to rule’s prelude.
                    auto cvl = consume_component_value();
                    rule.prelude.insert(rule.prelude.end(), cvl.cbegin(), cvl.cend());
                }
            }
        }

        css_simple_block consume_simple_block()
        {
            // Assert: the next token of input is <{-token>, <[-token>, or <(-token>.
            auto la = next_token();
            if(la->m_id != css_token::id::lbrace && la->m_id != css_token::id::lbracket && la->m_id != css_token::id::lparens) {
                throw parse_error{ "Expected block start token", *la };
            }
            // Let ending token be the mirror variant of the next token. (E.g. if it was called with <[-token>, the ending token is <]-token>.)
            const css_token::id end_token = la->m_id == css_token::id::lbrace 
                ? css_token::id::rbrace 
                : la->m_id == css_token::id::lbracket 
                    ? css_token::id::rbracket  
                    : css_token::id::rparens;
            // Let block be a new simple block with its associated token set to the next token and with its value initially set to an empty list.
            css_simple_block block;
            block.emplace_back(la);
            // Discard a token from input.
            discard_token();
            // Process input
            while(true) {
                auto la0 = next_token();
                if(la0->m_id == css_token::id::token_eof || la0->m_id == end_token) {
                    discard_token();
                    return block;
                } else {
                    auto cvl = consume_component_value();
                    block.insert(block.end(), cvl.cbegin(), cvl.cend());
                }
            }
        }

        css_component_value_list consume_component_value()
        {
            css_component_value_list cv;
            auto la = next_token();
            if(la->m_id == css_token::id::lbrace || la->m_id == css_token::id::lbracket || la->m_id == css_token::id::lparens) {
                cv = consume_simple_block();
            } else if(la->m_id == css_token::id::function) {
                cv = consume_function();
            } else {
                cv.emplace_back(consume_token());
            }
            return cv;
        }

        // To consume a list of component values from a token stream input, given an optional token stop token and an optional boolean nested (default false):
        css_component_value_list consume_component_value_list(bool nested = false, std::optional<css_token::id> stop_token = {})
        {
            // Let values be an empty list of component values.
            css_component_value_list cv_list;

            // process input
            while(true) {
                auto la = next_token();

                if(la->m_id == css_token::id::token_eof || (stop_token.has_value() && (la->m_id == stop_token.value()))) {
                    // Return values.
                    return cv_list;
                } else if(la->m_id == css_token::id::rbrace) {
                    // If nested is true, return values.
                    if(nested) {
                        return cv_list;
                    } else {
                        // Otherwise, this is a parse error. Consume a token from input and append the result to values.
                        spdlog::warn("Parse error");
                        cv_list.emplace_back(consume_token());
                    }
                } else {
                    // Consume a component value from input, and append the result to values.
                    auto cvl = consume_component_value();
                    cv_list.insert(cv_list.end(), cvl.cbegin(), cvl.cend());
                }
            }
        }

        css_rule_or_decl_list consume_block()
        {
            // assert that the next token is an { token
            if(next_token()->m_id != css_token::id::lbrace) {
                throw parse_error{ "Expected left brace({{) token", *next_token() };
            }
            // Discard a token from input. Consume a block’s contents from input and let rules be the result. Discard a token from input.
            discard_token();
            auto rules = consume_block_contents();
            discard_token();
            return rules;
        }

        css_function consume_function()
        {
            // assert that the next token is a <function-token>.
            if(next_token()->m_id != css_token::id::function) {
                throw parse_error{ "Expected function token", *next_token() };
            }

            // Consume a token from input, and let function be a new function with its name equal the returned token’s value, and a value set to an empty list.
            css_function fn;
            fn.emplace_back(consume_token());

            while(true) {
                auto la = next_token();
                if(la->m_id == css_token::id::rparens || la->m_id == css_token::id::token_eof) {
                    // Discard a token from input. Return function.
                    discard_token();
                    return fn;
                } else {
                    auto cvl = consume_component_value();
                    fn.insert(fn.end(), cvl.cbegin(), cvl.cend());
                }
            }
        }

        // To consume a declaration from a token stream input, given an optional bool nested (default false)
        std::optional<css_decl> consume_declaration(bool nested = false)
        {
            // Let decl be a new declaration, with an initially empty name and a value set to an empty list.
            css_decl decl;

            // 1. If the next token is an <ident-token>, consume a token from input and set decl's name to the token’s value. 
            if(next_token()->m_id == css_token::id::ident) {
                auto token = consume_token();
                decl.name = token->get_string_utf8();
            } else {
                // Otherwise, consume the remnants of a bad declaration from input, with nested, and return nothing.
                consume_bad_declaration(nested);
                return{ };
            }

            // 3. If the next token is a <colon-token>, discard a token from input. 
            if(next_token()->m_id == css_token::id::colon) {
                discard_token();
            } else {
                // Otherwise, consume the remnants of a bad declaration from input, with 
                // nested, and return nothing.
                consume_bad_declaration(nested);
                return{ };
            }

            // 5. Consume a list of component values from input, with nested, and with <semicolon-token> 
            //    as the stop token, and set decl’s value to the result.
            decl.value = consume_component_value_list(nested, css_token::id::semicolon);

            // 6. If the last two non-<whitespace-token>s in decl’s value are a <delim-token> with the 
            //    value "!" followed by an <ident-token> with a value that is an ASCII case-insensitive 
            //    match for "important", remove them from decl’s value and set decl’s important flag.
            if(decl.value.size() > 2) {
                auto& ultimate_token = decl.value[decl.value.size() - 1];
                auto& penultimate_token = decl.value[decl.value.size() - 2];

                if(penultimate_token->m_id != css_token::id::ident
                    && ascii_str_to_lower(penultimate_token->get_string_utf8()) == "important" 
                    && ultimate_token->m_id != css_token::id::delimiter
                    && ultimate_token->get_string_utf8() == "!") {
                    // we meet the criteria for an important flag. so set it and remove !important from the declartion.
                    decl.important = true;
                    // erase the tokens.
                    decl.value.erase(decl.value.cend() - 2, decl.value.cend());
                }
            }

            // 7. While the last item in decl’s value is a <whitespace-token>, remove that token.
            //    @note We have no whitespace tokens by this point.

            // 8. If decl’s name is a custom property name string, then set decl’s original 
            //    text to the segment of the original source text string corresponding to 
            //    the tokens of decl’s value. 
            //    Otherwise, if decl’s value contains a top-level simple block with an 
            //    associated token of <{-token>, and also contains any other non-<whitespace-token> 
            //    value, return nothing. (That is, a top-level {}-block is only allowed 
            //    as the entire value of a non-custom property.)
            //    Otherwise, if decl’s name is an ASCII case-insensitive match for 
            //    "unicode-range", consume the value of a unicode-range descriptor from 
            //    the segment of the original source text string corresponding to the 
            //    tokens returned by the consume a list of component values call, and 
            //    replace decl’s value with the result.
            // (n.b. skipping this clause -- just saying)

            // 9. If decl is valid in the current context, return it; otherwise return nothing. 
            return decl;
        }

        css_rule_or_decl_list consume_block_contents()
        {
            // Let rules be an empty list, containing either rules or lists of declarations.
            css_rule_or_decl_list rules;
            // Let decls be an empty list of declarations.
            css_decl_list decls;

            while(true) {
                // Grab lookahead token.
                auto la = next_token();

                // whitespace or ; -- discard token.
                if(la->m_id == css_token::id::semicolon) {
                    // discard token.
                    discard_token();
                } else if(la->m_id == css_token::id::token_eof || la->m_id == css_token::id::rbrace) {
                    // finished processing, return rules and declarations parsed.
                    // n.b. this is not in the spec, but is fixes a defect.
                    // https://github.com/w3c/csswg-drafts/issues/11017
                    if(!decls.empty()) {
                        rules.emplace_back(decls);
                        decls.clear();
                    } 
                    return rules;
                } else if(la->m_id == css_token::id::at) {
                    // If decls is not empty, append it to rules, and set decls to a fresh empty list of declarations. 
                    if(!decls.empty()) {
                        rules.emplace_back(decls);
                        decls.clear();
                    } 
                    // Consume an at-rule from input, with nested set to true. 
                    // If a rule was returned, append it to rules.
                    auto new_rule = consume_at_rule(true);
                    if(new_rule.has_value()) {
                        rules.emplace_back(new_rule.value());
                    }
                } else {
                    // Mark input.
                    mark();
                    // Consume a declaration from input, with nested set to true. If a declaration was 
                    // returned, append it to decls, and discard a mark from input.
                    auto decl = consume_declaration(true);
                    if(decl.has_value()) {
                        css_decl new_decl = decl.value();
                        decls.emplace_back(new_decl);
                        discard_mark();
                    } else {
                        restore_mark();
                        auto opt_rule = consume_qualified_rule(true, css_token::id::semicolon);
                        if(opt_rule.has_value()) {
                            auto rule = opt_rule.value();
                            if(rule.is_valid()) {
                                // If decls is not empty, append decls to rules, and set decls to a fresh
                                // empty list of declarations. Append the rule to rules.
                                rules.emplace_back(decls);
                                decls.clear();
                                rules.emplace_back(rule);
                            } else {
                                // invalid rule error
                                // If decls is not empty, append decls to rules, and set decls 
                                // to a fresh empty list of declarations. (Otherwise, do nothing.)
                                if(!decls.empty()) {
                                    rules.emplace_back(decls);
                                    decls.clear();
                                }
                            }
                        } else {
                            // nothing was returned so do nothing
                        }
                    }
                }
            }
        }

        /// @brief Consume a qualified rule, from a token stream input, given an optional token stop token and an optional bool nested (default false):
        /// @param nested An optional value specifying whether wee are in a nested context.
        /// @param end_token An optional end token to stop processing on.
        /// @return Either the rule that was parsed or nothing.
        std::optional<css_rule> consume_qualified_rule(bool nested = false, std::optional<css_token::id> stop_token = {})
        {
            // Create new rule, prelude, declarations and child rules are empty lists.
            css_rule r;
            r.type = css_rule_type::qualified;
            r.name = next_token()->get_string_utf8();

            while(true) {
                auto la = next_token();

                if(stop_token.has_value() && la->m_id == stop_token) {
                    // This is a parse error. Return nothing. 
                    spdlog::warn("Stop token detected while parsing qualified rule. {:r}", *la);
                    return{ };
               } else if(la->m_id == css_token::id::token_eof) {
                    // This is a parse error. Return nothing. 
                    spdlog::warn("end of input detected while parsing qualified rule.");
                    return{ };
                } else if(la->m_id == css_token::id::rbrace) {
                    // This is a parse error. If nested is true, return nothing. Otherwise, consume a token and append the result to rule’s prelude. 
                    if(nested) {
                        spdlog::warn("Qualified rule parse error, invalid '}}'. {:r}", *la);
                        return{ };
                    } else {
                        r.prelude.emplace_back(consume_token());
                    }
                } else if (la->m_id == css_token::id::lbrace) {
                    // If the first two non-<whitespace-token> values of rule’s prelude are an <ident-token> 
                    // whose value starts with "--" followed by a <colon-token>, then: 
                    //   * If nested is true, consume the remnants of a bad declaration from input, 
                    //     with nested set to true, and return nothing.
                    //   * If nested is false, consume a block from input, and return nothing.
                    if(is_custom_property(r.prelude)) {
                        if(nested) {
                            consume_bad_declaration(true);
                            return{ };
                        } else {
                            consume_block();
                            return{ };
                        }
                    } else {
                        // Otherwise, consume a block from input, and let child rules be the result. 
                        // If the first item of child rules is a list of declarations, remove it from 
                        // child rules and assign it to rule’s declarations. If any remaining items of 
                        // child rules are lists of declarations, replace them with nested declarations 
                        // rules containing the list as its sole child. Assign child rules to rule’s 
                        // child rules.
                        if(rule_from_block_helper(r)) {
                            // If rule is valid in the current context, return it. Otherwise, return nothing.
                            if(r.is_valid()) {
                                return r;
                            } else {
                                return { };
                            }
                        }
                    }
                } else {
                    // Consume a component value from input and append the result to rule’s prelude.
                    auto cvl = consume_component_value();
                    r.prelude.insert(r.prelude.end(), cvl.cbegin(), cvl.cend());
                }

            }
        }

    css_rule_list consume_stylesheet()
    {
        // Let rules be an initially empty list of rules.
        css_rule_list result;

        while(true) {
            auto la = next_token();

            if(la->m_id == css_token::id::token_eof) {
                // Return rules.
                return result;
            } else if(la->m_id == css_token::id::cdc || la->m_id == css_token::id::cdo) {
                discard_token();
            } else if(la->m_id == css_token::id::at) {
                auto at = consume_at_rule();
                if(at.has_value()) {
                    result.emplace_back(at.value());
                }
            } else {
                auto rule = consume_qualified_rule();
                if(rule.has_value()) {
                    result.emplace_back(rule.value());
                }
            }
        }
    }

    private:
        using index_type = size_t;
        css_token_list m_tokens;
        index_type m_index{ 0 };
        std::stack<index_type> m_marked_indicies;
    };


    std::optional<stylesheet> parse_stylesheeet(std::string_view utf8)
    {
        // Consume a stylesheet’s contents from input, and return the result. 
        parse_helper helper{ css_lexer(utf8) };

        auto rules = helper.consume_stylesheet();

        fmt::println("rules:");
        for(auto& r : rules) {
            fmt::print("{}", r.to_string());
        }

        if(rules.empty()) {
            return{ };
        }
        return stylesheet{};
    }

}