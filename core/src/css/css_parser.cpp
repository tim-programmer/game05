#include <algorithm>
#include <expected>
#include <iterator>
#include <optional>
#include <ranges>
#include <stack>
#include <utility>

#include <gtest/gtest.h>

#include "css.h"
#include "css_parser.h"
#include "css_component_value.h"
#include "css_property_parser.h"

namespace css {

    namespace parse {

        enum class css_parse_error {
            selector_expected,
            ident_expected,
        };

        // forward declarations
        struct css_rule;
        using css_rule_list = std::vector<css_rule>;
        struct css_decl;
        using css_decl_list = std::vector<css_decl>;

        static std::string cv_to_string(const css_component_value& cv);

        std::string cv_to_string(const css_component_value& cv) {
            std::string value_str;
            if(std::holds_alternative<css_function_ptr>(cv)) {
                value_str += std::get<css_function_ptr>(cv)->to_string() + " ";
            } else if(std::holds_alternative<css_simple_block_ptr>(cv)) {
                value_str += std::get<css_simple_block_ptr>(cv)->to_string() + " ";
            } else { 
                value_str += std::get<css_token_ptr>(cv)->to_string() + " ";
            }
            return value_str;
        }

        std::string css_function::to_string() {
            std::string value_str;
            for(auto& v : value) {
                value_str += " " + cv_to_string(v);
            }
            return fmt::format("{}: {}", name, value_str);
        }

        std::string css_simple_block::to_string() {
            std::string value_str;
            for(auto& v : value) {
                value_str += " " + cv_to_string(v);
            }
            return fmt::format("{}: {}", association, value_str);
        }

        std::vector<css_number> parse_cv_list_to_numbers(const css_component_value_list& cv_list, bool allow_solidus)
        {
            std::vector<css_number> result;
            for(auto &value : cv_list) {
                if(std::holds_alternative<css_token_ptr>(value)) {
                    auto tokenp = std::get<css_token_ptr>(value);
                    const auto& tok_str = tokenp->get_string_utf8();
                    if(*tokenp == css_token::id::delimiter) {
                        if(tok_str == "," || (allow_solidus && tok_str == "/")) {
                            // legitimate seperator
                        } else {
                            throw parse_error("While parsing component value list, unexpected delimeter. {}", tokenp, tok_str);
                        }
                    } else if(*tokenp == css_token::id::number) {
                        result.emplace_back(css_number::from_float(tokenp->numeric_value()));
                    } else if(*tokenp == css_token::id::percentage) {
                        result.emplace_back(css_number::from_percent(tokenp->numeric_value()));
                    }
                } else {
                    throw parse_error("While parsing component value list expected a token.");
                }
            }

            return result;
        }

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
                    value_str += " " + cv_to_string(v);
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
            property parse_declarations() const {
                property p;
                for(auto& decl : declarations) {
                    parse_property(p, decl.name, decl.value, decl.important);
                }
                return p;
            }
            std::string to_string(int indent = 0) const {
                std::string indent_str(static_cast<size_t>(indent), ' ');
                std::string sprelude;
                for(auto& cv : prelude) {
                    sprelude += cv_to_string(cv);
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
                std::transform(s.begin(), s.end(), std::back_inserter(res), 
                    [](unsigned char c){ return std::tolower(c); }
                );
                return res;
            }
        }

        // class parse_helper {
        // public:
        //     explicit parse_helper(const css_token_list& tokens) : m_tokens(tokens) {}

        //     css_token_ptr next_token() const noexcept
        //     {
        //         if(m_index >= m_tokens.size()) {
        //             static thread_local css_token_ptr css_eof_token = std::make_shared<css_token>(css_token::id::token_eof, 0, 0);
        //             return css_eof_token;
        //         }
        //         auto tok = m_tokens[m_index];
        //         //spdlog::debug("ntoken: {:r}", *tok);
        //         return tok;
        //     }

        //     bool empty() const noexcept { return *next_token() == css_token::id::token_eof; }

        //     css_token_ptr consume_token() noexcept
        //     {
        //         auto token = next_token();
        //         ++m_index;
        //         return token;
        //     }

        //     void discard_token() noexcept
        //     {
        //         if(!m_tokens.empty()) {
        //             ++m_index;
        //         }
        //     }

        //     void mark() { m_marked_indicies.emplace(m_index); }
        //     void restore_mark() { m_index = m_marked_indicies.top(); m_marked_indicies.pop(); }
        //     void discard_mark() { m_marked_indicies.pop(); }

        //     // To consume the remnants of a bad declaration from a token stream input, given a bool nested: 
        //     void consume_bad_declaration(bool nested = false)
        //     {
        //         while(true) {
        //             auto la = next_token();

        //             if(*la == css_token::id::token_eof || *la == css_token::id::semicolon) {
        //                 // Discard a token from input, and return nothing.
        //                 discard_token();
        //                 return;
        //             } else if(*la == css_token::id::rbrace) {
        //                 // If nested is true, return nothing. Otherwise, discard a token.
        //                 if(nested) {
        //                     return;
        //                 } else {
        //                     discard_token();
        //                 }
        //             } else {
        //                 // Consume a component value from input, and do nothing.
        //                 consume_component_value();
        //             }
        //         }
        //     }

        //     bool is_custom_property(const css_component_value_list& prelude) const {
        //         bool first_token{ true };
        //         for(auto& p : prelude) {
        //             if(std::holds_alternative<css_token_ptr>(p)){
        //                 auto token = std::get<css_token_ptr>(p);
        //                 if(first_token) {
        //                     if(*token == css_token::id::ident && token->get_string_utf8().starts_with("--")) {
        //                         first_token = false;
        //                     }
        //                 } else {
        //                     // check for colon as second token.
        //                     if(*token == css_token::id::colon) {
        //                         return true;
        //                     }
        //                 }
        //             }
        //         }
        //         return false;
        //     }

        //     // @param[in,out] r The rule to add the consumed block of rules and declarations to.
        //     // @return false if there were no child rules parsed.
        //     // @return true if the child rules were parsed and added to the parameter r.
        //     bool rule_from_block_helper(css_rule& r)
        //     {
        //         // Consume a block from input, and let child rules be the result. 
        //         // If the first item of child rules is a list of declarations, remove it from 
        //         // child rules and assign it to rule’s declarations. If any remaining items of 
        //         // child rules are lists of declarations, replace them with nested declarations 
        //         // rules containing the list as its sole child. Assign child rules to rule’s 
        //         // child rules.
        //         auto child_rules = consume_block();
        //         if(!child_rules.empty()) {
        //             if(std::holds_alternative<css_decl_list>(child_rules[0])) {
        //                 r.declarations = std::get<css_decl_list>(child_rules[0]);
        //                 child_rules.erase(child_rules.cbegin());
        //             }
        //             css_rule_list new_child_rules;
        //             for(auto& child : child_rules) {
        //                 if(std::holds_alternative<css_decl_list>(child)) {
        //                     css_rule nested_rule;
        //                     nested_rule.type = css_rule_type::nested_declaration;
        //                     nested_rule.declarations = std::get<css_decl_list>(child);
        //                     new_child_rules.emplace_back(nested_rule);
        //                 } else {
        //                     new_child_rules.emplace_back(std::get<css_rule>(child));
        //                 }
        //             }
        //             r.children = new_child_rules;
        //             return true;
        //         }
        //         return false;
        //     }

        //     std::optional<css_rule> consume_at_rule(bool nested = false)
        //     {
        //         css_rule rule;

        //         // assert that the next token is an @ token
        //         if(*next_token() != css_token::id::at) {
        //             throw parse_error{ "Expected @ token", *next_token() };
        //         }
        //         // Consume a token from input, and let rule be a new at-rule with 
        //         // its name set to the returned token’s value, its prelude initially 
        //         // set to an empty list, and no declarations or child rules.
        //         auto token = consume_token();
        //         rule.type = css_rule_type::at;
        //         rule.name = token->get_string_utf8();
        //         while(true) {
        //             auto la = next_token();

        //             if(*la == css_token::id::token_eof || *la == css_token::id::semicolon) {
        //                 // Discard a token from input. If rule is valid in the current context, return it; otherwise return nothing
        //                 discard_token();
        //                 if(rule.is_valid()) {
        //                     return rule;
        //                 } else {
        //                     return { };
        //                 }
        //             } else if(*la == css_token::id::rbrace) {
        //                 // if nested is true 
        //                 //     if rule is valid in the current context, return it, otherwise, return nothing.
        //                 // otherwise, consume a token and append the result to rule’s prelude.
        //                 if(nested) {
        //                     if(rule.is_valid()) {
        //                         return { rule };
        //                     } else {
        //                         return { };
        //                     }
        //                 } else {
        //                     token = consume_token();
        //                     rule.prelude.emplace_back(token);
        //                 }
        //             } else if(*la == css_token::id::lbrace) {
        //                 // Consume a block from input, and assign the result to rule’s child rules. 
        //                 // Note: If the result contains lists of declarations, how they’re 
        //                 // materialized in the CSSOM depends on the rule. Some turn them 
        //                 // all into nested declarations rules, others will treat them 
        //                 // all as declarations, and others will treat the first item 
        //                 // differently from the rest.
        //                 // @note Currently turning the declaractions into nested declarations.
        //                 auto child_rules = consume_block();

        //                 for(auto& child : child_rules) {
        //                     if(std::holds_alternative<css_decl_list>(child)) {
        //                         css_rule nested_rule;
        //                         nested_rule.type = css_rule_type::nested_declaration;
        //                         nested_rule.declarations = std::get<css_decl_list>(child);
        //                         rule.children.emplace_back(nested_rule);
        //                     } else {
        //                         rule.children.emplace_back(std::get<css_rule>(child));
        //                     }
        //                 }

        //                 if(rule.is_valid()) {
        //                     return { rule };
        //                 } else {
        //                     return { };
        //                 }
        //             } else {
        //                 // Consume a component value from input and append the returned value to rule’s prelude.
        //                 rule.prelude.emplace_back(consume_component_value());
        //             }
        //         }
        //     }

        //     css_simple_block_ptr consume_simple_block()
        //     {
        //         // Assert: the next token of input is <{-token>, <[-token>, or <(-token>.
        //         auto la = next_token();
        //         if(*la != css_token::id::lbrace && *la != css_token::id::lbracket && *la != css_token::id::lparens) {
        //             throw parse_error{ "Expected block start token", *la };
        //         }
        //         // Let ending token be the mirror variant of the next token. (E.g. if it was called with <[-token>, the ending token is <]-token>.)
        //         const css_token::id end_token = *la == css_token::id::lbrace 
        //             ? css_token::id::rbrace 
        //             : *la == css_token::id::lbracket 
        //                 ? css_token::id::rbracket  
        //                 : css_token::id::rparens;
        //         // Let block be a new simple block with its associated token set to the next token and with its value initially set to an empty list.
        //         auto block = std::make_shared<css_simple_block>();
        //         block->value.emplace_back(la);
        //         // Discard a token from input.
        //         discard_token();
        //         // Process input
        //         while(true) {
        //             la = next_token();
        //             if(*la == css_token::id::token_eof || *la == end_token) {
        //                 discard_token();
        //                 return block;
        //             } else {
        //                 block->value.emplace_back(consume_component_value());
        //             }
        //         }
        //     }

        //     css_component_value consume_component_value()
        //     {
        //         auto la = next_token();
        //         if(*la == css_token::id::lbrace || *la == css_token::id::lbracket || *la == css_token::id::lparens) {
        //             return consume_simple_block();
        //         } else if(*la == css_token::id::function) {
        //             return consume_function();
        //         }
        //         return consume_token();
        //     }

        //     // To consume a list of component values from a token stream input, given an optional token stop token and an optional boolean nested (default false):
        //     css_component_value_list consume_component_value_list(bool nested = false, std::optional<css_token::id> stop_token = {})
        //     {
        //         // Let values be an empty list of component values.
        //         css_component_value_list cv_list;

        //         // process input
        //         while(true) {
        //             auto la = next_token();

        //             if(*la == css_token::id::token_eof || (stop_token.has_value() && (*la == stop_token.value()))) {
        //                 // Return values.
        //                 return cv_list;
        //             } else if(*la == css_token::id::rbrace) {
        //                 // If nested is true, return values.
        //                 if(nested) {
        //                     return cv_list;
        //                 } else {
        //                     // Otherwise, this is a parse error. Consume a token from input and append the result to values.
        //                     spdlog::warn("Parse error");
        //                     cv_list.emplace_back(consume_token());
        //                 }
        //             } else {
        //                 // Consume a component value from input, and append the result to values.
        //                 cv_list.emplace_back(consume_component_value());
        //             }
        //         }
        //     }

        //     css_rule_or_decl_list consume_block()
        //     {
        //         // assert that the next token is an { token
        //         if(*next_token() != css_token::id::lbrace) {
        //             throw parse_error{ "Expected left brace({{) token", *next_token() };
        //         }
        //         // Discard a token from input. Consume a block’s contents from input and let rules be the result. Discard a token from input.
        //         discard_token();
        //         auto rules = consume_block_contents();
        //         discard_token();
        //         return rules;
        //     }

        //     css_function_ptr consume_function()
        //     {
        //         // assert that the next token is a <function-token>.
        //         if(*next_token() != css_token::id::function) {
        //             throw parse_error{ "Expected function token", *next_token() };
        //         }

        //         // Consume a token from input, and let function be a new function with its name equal the returned token’s value, and a value set to an empty list.
        //         css_function_ptr fn = std::make_shared<css_function>();
        //         fn->name = consume_token()->get_string_utf8();

        //         while(true) {
        //             auto la = next_token();
        //             if(*la == css_token::id::rparens || *la == css_token::id::token_eof) {
        //                 // Discard a token from input. Return function.
        //                 discard_token();
        //                 return fn;
        //             } else {
        //                 fn->value.emplace_back(consume_component_value());
        //             }
        //         }
        //     }

        //     // To consume a declaration from a token stream input, given an optional bool nested (default false)
        //     std::optional<css_decl> consume_declaration(bool nested = false)
        //     {
        //         // Let decl be a new declaration, with an initially empty name and a value set to an empty list.
        //         css_decl decl;

        //         // 1. If the next token is an <ident-token>, consume a token from input and set decl's name to the token’s value. 
        //         if(*next_token() == css_token::id::ident) {
        //             auto token = consume_token();
        //             decl.name = token->get_string_utf8();
        //         } else {
        //             // Otherwise, consume the remnants of a bad declaration from input, with nested, and return nothing.
        //             consume_bad_declaration(nested);
        //             return{ };
        //         }

        //         // 3. If the next token is a <colon-token>, discard a token from input. 
        //         if(*next_token() == css_token::id::colon) {
        //             discard_token();
        //         } else {
        //             // Otherwise, consume the remnants of a bad declaration from input, with 
        //             // nested, and return nothing.
        //             consume_bad_declaration(nested);
        //             return{ };
        //         }

        //         // 5. Consume a list of component values from input, with nested, and with <semicolon-token> 
        //         //    as the stop token, and set decl’s value to the result.
        //         decl.value = consume_component_value_list(nested, css_token::id::semicolon);

        //         // 6. If the last two non-<whitespace-token>s in decl’s value are a <delim-token> with the 
        //         //    value "!" followed by an <ident-token> with a value that is an ASCII case-insensitive 
        //         //    match for "important", remove them from decl’s value and set decl’s important flag.
        //         if(decl.value.size() > 2) {
        //             auto& ultimate_token = decl.value[decl.value.size() - 1];
        //             auto& penultimate_token = decl.value[decl.value.size() - 2];

        //             if(std::holds_alternative<css_token_ptr>(ultimate_token)
        //                 && std::holds_alternative<css_token_ptr>(penultimate_token)) {

        //                 auto u_token = std::get<css_token_ptr>(ultimate_token);
        //                 auto p_token = std::get<css_token_ptr>(penultimate_token);

        //                 if(*p_token != css_token::id::ident
        //                     && ascii_str_to_lower(p_token->get_string_utf8()) == "important" 
        //                     && *u_token != css_token::id::delimiter
        //                     && u_token->get_string_utf8() == "!") {
        //                     // we meet the criteria for an important flag. so set it and remove !important from the declartion.
        //                     decl.important = true;
        //                     // erase the tokens.
        //                     decl.value.erase(decl.value.cend() - 2, decl.value.cend());
        //                 }
        //             }
        //         }

        //         // 7. While the last item in decl’s value is a <whitespace-token>, remove that token.
        //         //    @note We have no whitespace tokens by this point.

        //         // 8. If decl’s name is a custom property name string, then set decl’s original 
        //         //    text to the segment of the original source text string corresponding to 
        //         //    the tokens of decl’s value. 
        //         //    Otherwise, if decl’s value contains a top-level simple block with an 
        //         //    associated token of <{-token>, and also contains any other non-<whitespace-token> 
        //         //    value, return nothing. (That is, a top-level {}-block is only allowed 
        //         //    as the entire value of a non-custom property.)
        //         //    Otherwise, if decl’s name is an ASCII case-insensitive match for 
        //         //    "unicode-range", consume the value of a unicode-range descriptor from 
        //         //    the segment of the original source text string corresponding to the 
        //         //    tokens returned by the consume a list of component values call, and 
        //         //    replace decl’s value with the result.
        //         // (n.b. skipping this clause -- just saying)

        //         // 9. If decl is valid in the current context, return it; otherwise return nothing. 
        //         return decl;
        //     }

        //     css_rule_or_decl_list consume_block_contents()
        //     {
        //         // Let rules be an empty list, containing either rules or lists of declarations.
        //         css_rule_or_decl_list rules;
        //         // Let decls be an empty list of declarations.
        //         css_decl_list decls;

        //         while(true) {
        //             // Grab lookahead token.
        //             auto la = next_token();

        //             // whitespace or ; -- discard token.
        //             if(*la == css_token::id::semicolon) {
        //                 // discard token.
        //                 discard_token();
        //             } else if(*la == css_token::id::token_eof || *la == css_token::id::rbrace) {
        //                 // finished processing, return rules and declarations parsed.
        //                 // n.b. this is not in the spec, but is fixes a defect.
        //                 // https://github.com/w3c/csswg-drafts/issues/11017
        //                 if(!decls.empty()) {
        //                     rules.emplace_back(decls);
        //                     decls.clear();
        //                 } 
        //                 return rules;
        //             } else if(*la == css_token::id::at) {
        //                 // If decls is not empty, append it to rules, and set decls to a fresh empty list of declarations. 
        //                 if(!decls.empty()) {
        //                     rules.emplace_back(decls);
        //                     decls.clear();
        //                 } 
        //                 // Consume an at-rule from input, with nested set to true. 
        //                 // If a rule was returned, append it to rules.
        //                 auto new_rule = consume_at_rule(true);
        //                 if(new_rule.has_value()) {
        //                     rules.emplace_back(new_rule.value());
        //                 }
        //             } else {
        //                 // Mark input.
        //                 mark();
        //                 // Consume a declaration from input, with nested set to true. If a declaration was 
        //                 // returned, append it to decls, and discard a mark from input.
        //                 auto decl = consume_declaration(true);
        //                 if(decl.has_value()) {
        //                     css_decl new_decl = decl.value();
        //                     decls.emplace_back(new_decl);
        //                     discard_mark();
        //                 } else {
        //                     restore_mark();
        //                     auto opt_rule = consume_qualified_rule(true, css_token::id::semicolon);
        //                     if(opt_rule.has_value()) {
        //                         auto rule = opt_rule.value();
        //                         if(rule.is_valid()) {
        //                             // If decls is not empty, append decls to rules, and set decls to a fresh
        //                             // empty list of declarations. Append the rule to rules.
        //                             rules.emplace_back(decls);
        //                             decls.clear();
        //                             rules.emplace_back(rule);
        //                         } else {
        //                             // invalid rule error
        //                             // If decls is not empty, append decls to rules, and set decls 
        //                             // to a fresh empty list of declarations. (Otherwise, do nothing.)
        //                             if(!decls.empty()) {
        //                                 rules.emplace_back(decls);
        //                                 decls.clear();
        //                             }
        //                         }
        //                     } else {
        //                         // nothing was returned so do nothing
        //                     }
        //                 }
        //             }
        //         }
        //     }

        //     /// @brief Consume a qualified rule, from a token stream input, given an optional token stop token and an optional bool nested (default false):
        //     /// @param nested An optional value specifying whether wee are in a nested context.
        //     /// @param end_token An optional end token to stop processing on.
        //     /// @return Either the rule that was parsed or nothing.
        //     std::optional<css_rule> consume_qualified_rule(bool nested = false, std::optional<css_token::id> stop_token = {})
        //     {
        //         // Create new rule, prelude, declarations and child rules are empty lists.
        //         css_rule r;
        //         r.type = css_rule_type::qualified;
        //         r.name = next_token()->get_string_utf8();

        //         while(true) {
        //             auto la = next_token();

        //             if(stop_token.has_value() && *la == stop_token) {
        //                 // This is a parse error. Return nothing. 
        //                 spdlog::warn("Stop token detected while parsing qualified rule. {:r}", *la);
        //                 return{ };
        //         } else if(*la == css_token::id::token_eof) {
        //                 // This is a parse error. Return nothing. 
        //                 spdlog::warn("end of input detected while parsing qualified rule.");
        //                 return{ };
        //             } else if(*la == css_token::id::rbrace) {
        //                 // This is a parse error. If nested is true, return nothing. Otherwise, consume a token and append the result to rule’s prelude. 
        //                 if(nested) {
        //                     spdlog::warn("Qualified rule parse error, invalid '}}'. {:r}", *la);
        //                     return{ };
        //                 } else {
        //                     r.prelude.emplace_back(consume_token());
        //                 }
        //             } else if (*la == css_token::id::lbrace) {
        //                 // If the first two non-<whitespace-token> values of rule’s prelude are an <ident-token> 
        //                 // whose value starts with "--" followed by a <colon-token>, then: 
        //                 //   * If nested is true, consume the remnants of a bad declaration from input, 
        //                 //     with nested set to true, and return nothing.
        //                 //   * If nested is false, consume a block from input, and return nothing.
        //                 if(is_custom_property(r.prelude)) {
        //                     if(nested) {
        //                         consume_bad_declaration(true);
        //                         return{ };
        //                     } else {
        //                         consume_block();
        //                         return{ };
        //                     }
        //                 } else {
        //                     // Otherwise, consume a block from input, and let child rules be the result. 
        //                     // If the first item of child rules is a list of declarations, remove it from 
        //                     // child rules and assign it to rule’s declarations. If any remaining items of 
        //                     // child rules are lists of declarations, replace them with nested declarations 
        //                     // rules containing the list as its sole child. Assign child rules to rule’s 
        //                     // child rules.
        //                     if(rule_from_block_helper(r)) {
        //                         // If rule is valid in the current context, return it. Otherwise, return nothing.
        //                         if(r.is_valid()) {
        //                             return r;
        //                         } else {
        //                             return { };
        //                         }
        //                     }
        //                 }
        //             } else {
        //                 // Consume a component value from input and append the result to rule’s prelude.
        //                 r.prelude.emplace_back(consume_component_value());
        //             }
        //         }
        //     }

        // css_rule_list consume_stylesheet()
        // {
        //     // Let rules be an initially empty list of rules.
        //     css_rule_list result;

        //     while(true) {
        //         auto la = next_token();

        //         if(*la == css_token::id::token_eof) {
        //             // Return rules.
        //             return result;
        //         } else if(*la == css_token::id::cdc || *la == css_token::id::cdo) {
        //             discard_token();
        //         } else if(*la == css_token::id::at) {
        //             auto at = consume_at_rule();
        //             if(at.has_value()) {
        //                 result.emplace_back(at.value());
        //             }
        //         } else {
        //             auto rule = consume_qualified_rule();
        //             if(rule.has_value()) {
        //                 result.emplace_back(rule.value());
        //             }
        //         }
        //     }
        // }

        // private:
        //     using index_type = size_t;
        //     css_token_list m_tokens;
        //     index_type m_index{ 0 };
        //     std::stack<index_type> m_marked_indicies;
        // };

        class parse_helper_css2 
        {
        public:
            explicit parse_helper_css2(const css_token_list& tokens) : m_tokens(tokens) {}

            css_rule_list consume_stylesheet()
            {
                // Let rules be an initially empty list of rules.
                css_rule_list result;

                while(true) {
                    auto la = next_token();
                    if(*la == css_token::id::at) {
                        auto rule = consume_at_rule();
                        if(rule.has_value()) {
                            result.emplace_back(rule);
                        }
                    } else if(*la == css_token::id::cdc || *la == css_token::id::cdo) {
                        consume_token();
                    } else if(*la == css_token::id::whitespace) {
                        consume_whitespace();
                    } else {
                        auto rule = consume_ruleset();
                    }
                }

                return { };
            }

            std::optional<css_rule> consume_ruleset()
            {
                auto sel = consume_selector();

            }

            std::expected<selector_ptr, css_parse_error> consume_selector()
            {
                auto la = next_token();
                if(*la == css_token::id::ident || (*la == css_token::id::delimiter && la->get_string_utf8() == "*")) {
                    // element_name ::= IDENT | '*'
                    
                    consume_token();
                } else if(*la == css_token::id::hash) {

                    consume_token();
                } else if(*la == css_token::id::delimiter && la->get_string_utf8() == ".") {
                    consume_token();
                    la = next_token();
                    if(*la != css_token::id::ident) {
                        return std::unexpected(css_parse_error::ident_expected);
                    }
                    consume_token();
                }
            }

            std::optional<css_rule> consume_at_rule()
            {
                css_rule rule;

                // We should have confirmed that we had an at token before calling this.
                // Consume a token from input, and let rule be a new at-rule with 
                // its name set to the returned token’s value, its prelude initially 
                // set to an empty list, and no declarations or child rules.
                auto token = consume_token();
                rule.type = css_rule_type::at;
                rule.name = token->get_string_utf8();
                while(true) {
                    auto la = next_token();

                    if(*la == css_token::id::token_eof || *la == css_token::id::semicolon) {
                        // Discard a token from input. If rule is valid in the current context, return it; otherwise return nothing
                        discard_token();
                        if(rule.is_valid()) {
                            return rule;
                        } else {
                            return { };
                        }
                    } else if(*la == css_token::id::rbrace) {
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
                    } else if(*la == css_token::id::lbrace) {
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
                        rule.prelude.emplace_back(consume_component_value());
                    }
                }
                
            }

            css_token_ptr next_token() const noexcept
            {
                if(m_index >= m_tokens.size()) {
                    static thread_local css_token_ptr css_eof_token = std::make_shared<css_token>(css_token::id::token_eof, 0, 0);
                    return css_eof_token;
                }
                auto tok = m_tokens[m_index];
                return tok;
            }

            bool empty() const noexcept { return *next_token() == css_token::id::token_eof; }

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

            void consume_whitespace() 
            {
                css_token_ptr la = next_token();
                while(*la == css_token::id::whitespace) {
                    consume_token();
                    la = next_token();
                }
            }
        private:
            using index_type = size_t;
            css_token_list m_tokens;
            index_type m_index{ 0 };
            std::stack<index_type> m_marked_indicies;
        };

    } // namespace parse

    namespace syntax {

        class selector_helper {
        public:
            selector_helper() = default;
            selector_list parse(const parse::css_component_value_list& selector_list) {
                m_it = selector_list.cbegin();
                m_end = selector_list.cend();
                // Populate the lookahead buffer on starting.
                advance(m_la.size());

                // <selector-list> = <complex-selector-list>
                consume_complex_selector_list();

                return m_selector_list;
            }
            void consume_complex_selector_list()
            {
                // <complex-selector-list> = <complex-selector>#
                // m_live_selectors.emplace(std::make_shared<complex_selector>());
                consume_complex_selector();
                while(is_comma()) {
                    advance(1);
                    // m_selector_list.emplace_back(m_live_selectors.top());
                    // m_live_selectors.pop();
                    // m_live_selectors.emplace(std::make_shared<complex_selector>());
                    consume_complex_selector();
                }
                // m_selector_list.emplace_back(m_live_selectors.top());
                // m_live_selectors.pop();
            }
            void consume_complex_selector()
            {
                // <complex-selector> = <complex-selector-unit> [ <combinator>? <complex-selector-unit> ]*
                m_live_selectors.emplace(std::make_shared<complex_selector>());

                consume_complex_selector_unit();
                bool processing{ true };
                while(processing) {
                    if(is_combinator()) {
                        consume_combinator();
                    }
                    
                    processing = is_complex_selector_unit() > 0;
                    if(processing) {
                        // no combinator would be a whitespace between selectors, e.g "body div"
                        // which is the descendent combinator.
                        consume_complex_selector_unit();
                    }
                }
                m_selector_list.emplace_back(m_live_selectors.top());
                m_live_selectors.pop();
            }
            void consume_combinator() {
                combinator::value comb{ combinator::value::none };
                if(has_token_id(css_token::id::whitespace)) {
                    advance();
                    comb = combinator::value::descendent;
                } else {
                    const auto& csymbol = std::get<css_token_ptr>(m_la[0])->get_string_utf8();
                    advance();
                    if(csymbol == "+") {
                        comb = combinator::value::next;
                    } else if(csymbol == "~") {
                        comb = combinator::value::subsequent;
                    } else if(csymbol == ">") {
                        comb = combinator::value::child;
                    } else {
                        comb = combinator::value::column;
                        advance();
                    }
                }
                // combinator's get added on to the end of the current item on selector list
                // rather than the live list.
                auto csel = std::make_shared<combinator>(comb);
                m_live_selectors.top()->add_selector(csel);
            }
            bool is_combinator(int lookahead = 0) {
                // <combinator> = '>' | '+' | '~' | [ '|' '|' ]
                if(is_delimeter("+", lookahead) || is_delimeter(">", lookahead) || is_delimeter("~", lookahead)) {
                    return true;
                }
                if(has_token_id(css_token::id::whitespace, lookahead)) {
                    return true;
                }
                if(is_delimeter("|", lookahead) && is_delimeter("|", lookahead + 1)) {
                    return true;
                }
                return false;
            }
            int is_complex_selector_unit() {
                // <compound-selector>? <pseudo-compound-selector>*
                int lookahead = is_compound_selector();
                int tokens = 0;
                if((tokens = is_pseudo_compound_selector(lookahead)) != 0) {
                    return lookahead + tokens;
                }
                return lookahead;
            }
            void consume_complex_selector_unit() {
                // [ <compound-selector>? <pseudo-compound-selector>* ]!
                if(is_compound_selector()) {
                    consume_compound_selector();
                }
                while(is_pseudo_compound_selector()) {
                    consume_pseudo_compound_selector();
                }
            }
            bool is_pseudo_compound_selector(int lookahead = 0) {
                // pseudo-compound-selector = <pseudo-element-selector> <pseudo-class-selector>*
                int tokens = 0;
                if((is_pseudo_element_selector(lookahead)) == 0) {
                    return 0;
                }
                lookahead += tokens;
                int pcs_tokens = 0;
                if((pcs_tokens = is_pseudo_class_selector(lookahead)) != 0) {
                    return pcs_tokens + tokens;
                }
                return 0; 
            }
            bool consume_pseudo_compound_selector() {
                // pseudo-compound-selector = <pseudo-element-selector> <pseudo-class-selector>*
                m_live_selectors.emplace(std::make_shared<pseudo_compound_selector>());
                int tokens = 0;
                if((tokens = is_pseudo_element_selector()) == 0) {
                    throw parse_error("Expected pseudo element selector.");
                }
                consume_pseudo_element_selector();
                while((tokens = is_pseudo_class_selector()) != 0) {
                    advance(tokens);
                }
                m_selector_list.emplace_back(m_live_selectors.top());
                m_live_selectors.pop();
                return true;
            }
            int is_pseudo_element_selector(int lookahead = 0) {
                // <pseudo-element-selector> = : <pseudo-class-selector> | <legacy-pseudo-element-selector>
                if(is_delimeter(":", lookahead)) {
                    const int pcs_tokens = is_pseudo_class_selector(lookahead + 1);
                    if(pcs_tokens != 0) {
                        return pcs_tokens + 1;
                    }
                }
                const int lpes_tokens = is_legacy_pseudo_element_selector(lookahead + 1);
                if(lpes_tokens != 0) {
                    return lpes_tokens + 1;
                }
                return 0;
            }
            void consume_pseudo_element_selector() {
                // <pseudo-element-selector> = : <pseudo-class-selector> | <legacy-pseudo-element-selector>
                // skip ':'
                advance();
                if(is_pseudo_class_selector()) {
                    consume_pseudo_class_selector();
                } else {
                    m_live_selectors.top()->add_selector(std::make_shared<pseudo_element_selector>(std::get<css_token_ptr>(m_la[0])->get_string_utf8()));
                    // skip ident.
                    advance();
                }
            }
            int is_legacy_pseudo_element_selector(int lookahead) {
                // : [before | after | first-line | first-letter]
                if(!is_delimeter(":", lookahead)) {
                    return 0;
                }
                if(has_token_id(css_token::id::ident), lookahead + 1) {
                    auto& value = std::get<css_token_ptr>(m_la[lookahead + 1])->get_string_utf8();
                    if(value == "before" || value == "after" || value == "first-line" || value == "first-letter") {
                        return 2;
                    }
                }
                return 0;
            }
            int is_compound_selector() {
                // [ <type-selector>? <subclass-selector>* ]!
                const int type_sel_tokens = is_type_selector();
                int tokens = 0;
                while((tokens = is_subclass_selector(type_sel_tokens)) != 0) {
                    return tokens + type_sel_tokens;
                }
                return tokens + type_sel_tokens;
            }
            void consume_compound_selector() {
                // [ <type-selector>? <subclass-selector>* ]!
                auto cmpnd_selector = std::make_shared<compound_selector>();
                m_live_selectors.emplace(cmpnd_selector);
                if(is_type_selector()) {
                    consume_type_selector();
                }
                while(is_subclass_selector()) {
                    consume_subclass_selector();
                }
                m_live_selectors.pop();

                // add compound seleector as a child of current top
                m_live_selectors.top()->add_selector(cmpnd_selector);
            }
            int is_subclass_selector(int lookahead = 0) {
                // <subclass-selector> = <id-selector> | <class-selector> | <attribute-selector> | <pseudo-class-selector>

                // <id-selector> = <hash-token>
                if(has_token_id(css_token::id::hash, lookahead)) {
                    return 1;
                }
                // <class-selector> = '.' <ident-token>
                if(is_delimeter(".", lookahead) && has_token_id(css_token::id::ident, lookahead + 1)) {
                    return 2;
                }

                int attr_tokens = 0;
                if((attr_tokens = is_attribute_selector(lookahead)) != 0) {
                    return attr_tokens;
                }

                int pcs_tokens = 0;
                if((pcs_tokens = is_pseudo_class_selector(lookahead)) != 0) {
                    return pcs_tokens;
                }
                return 0;
            }
            void consume_subclass_selector() {
                // <subclass-selector> = <id-selector> | <class-selector> | <attribute-selector> | <pseudo-class-selector>
                if(has_token_id(css_token::id::hash)) {
                    auto& id_string = std::get<css_token_ptr>(m_la[0])->get_string_utf8();
                    auto id_sel = std::make_shared<id_selector>(id_string);
                    m_live_selectors.top()->add_selector(id_sel);
                    advance();
                } else if(is_delimeter(".") && has_token_id(css_token::id::ident, 1)) {
                    auto& class_string = std::get<css_token_ptr>(m_la[1])->get_string_utf8();
                    auto cls_sel = std::make_shared<class_selector>(class_string);
                    m_live_selectors.top()->add_selector(cls_sel);
                    advance(2);
                } else if(is_pseudo_class_selector()) {
                    consume_pseudo_class_selector();
                } else {
                    consume_attribute_selector();
                }
            }
            int is_attribute_selector(int lookahead = 0) {
                // <attribute-selector> = '[' <wq-name> ']' | '[' <wq-name> <attr-matcher> [ <string-token> | <ident-token> ] <attr-modifier>? ']'
                int tokens = 0;
                if(!is_delimeter("[", lookahead)) {
                    return 0;
                }
                ++lookahead;
                ++tokens;
                int wq_tokens = 0;
                if((wq_tokens = is_wq_name(lookahead)) == 0) {
                    return 0;
                }
                lookahead += wq_tokens;
                tokens += wq_tokens;
                if(is_delimeter("]", lookahead)) {
                    return tokens;
                } else  {
                    // <attr-matcher>
                    int attr_tokens = 0;
                    if((attr_tokens = is_attr(lookahead)) == 0) {
                        return 0;
                    }
                    tokens += attr_tokens;
                    lookahead += attr_tokens;

                    // [ <string-token> | <ident-token> ]
                    if(!has_token_id(css_token::id::ident, lookahead) && !has_token_id(css_token::id::string, lookahead)) {
                        return 0;
                    }
                    ++tokens;
                    ++lookahead;
                    // <attr-modifier>?
                    // <attr-modifier> = i | s
                    if(has_token_id(css_token::id::string, lookahead)) {
                        auto& str = std::get<css_token_ptr>(m_la[0])->get_string_utf8();
                        if(str == "i" || str == "s" || str == "I" || str == "S") {
                            ++tokens;
                            ++lookahead;
                        } else {
                            return 0;
                        }
                    }

                    // ']'
                    if(is_delimeter("]", lookahead)) {
                        ++tokens;
                        ++lookahead;
                        return tokens;
                    }
                }
                return 0;
            }
            void consume_attribute_selector() {
                // <attribute-selector> = '[' <wq-name> ']' | '[' <wq-name> <attr-matcher> [ <string-token> | <ident-token> ] <attr-modifier>? ']'
                if(!is_delimeter("[")) {
                    throw parse_error("expected '[' to start attribute selector.");
                }
                advance(1);

                auto asel = std::make_shared<attribute_selector>();

                asel->set_attribute_name(consume_wq_name());
                if(is_delimeter("]")) {
                    advance(1);
                    m_live_selectors.top()->add_selector(asel);
                    return;
                }

                auto& match = std::get<css_token_ptr>(m_la[0])->get_string_utf8();
                attribute_selector::matcher m{ attribute_selector::matcher::none };
                int adv = 2;
                if(match == "=") {
                    m = attribute_selector::matcher::exact;
                    adv = 1;
                } else if(match == "~") {
                    m = attribute_selector::matcher::include;
                } else if(match == "*") {
                    m = attribute_selector::matcher::substring;
                } else if(match == "$") {
                    m = attribute_selector::matcher::suffix;
                } else if(match == "|") {
                    m = attribute_selector::matcher::dash;
                } else if(match == "^") {
                    m = attribute_selector::matcher::prefix;
                } else {
                    throw parse_error("expected attribute-matcher e.g. ~=, *=, =, $=, |=, ^=");
                }
                asel->set_matcher(m);
                advance(adv);

                // [ <string-token> | <ident-token> ]
                // XXX change this to a comma seperated list
                asel->add_value(std::get<css_token_ptr>(m_la[0])->get_string_utf8());
                advance(1);

                attribute_selector::case_sense sense{ attribute_selector::case_sense::sensitive };
                if(has_token_id(css_token::id::string)) {
                    auto& str = std::get<css_token_ptr>(m_la[0])->get_string_utf8();
                    if(str == "i" || str == "I") {
                        sense = attribute_selector::case_sense::insensitive;
                    } else if(str == "s" || str == "S") {
                        sense = attribute_selector::case_sense::sensitive;
                    }
                    advance();
                }
                asel->set_case_sensitivity(sense);

                if(is_delimeter("]")) {
                    advance(1);
                    m_live_selectors.top()->add_selector(asel);
                    return;
                }
                throw parse_error("Expected ']' to terminate attribute selector.");
            }
            int is_attr(int lookahead = 0) {
                // <attr-matcher> = [ '~' | '|' | '^' | '$' | '*' ]? '='
                if(is_delimeter("=", lookahead)) {
                    return 1;
                }
                if((is_delimeter("~", lookahead) 
                    || !is_delimeter("|", lookahead) 
                    || !is_delimeter("~", lookahead) 
                    || !is_delimeter("^", lookahead) 
                    || !is_delimeter("$", lookahead) 
                    || !is_delimeter("*", lookahead)) 
                        && is_delimeter("=", 1)) {
                    return 2;
                }
                return 0;
            }
            int is_pseudo_class_selector(int lookahead = 0) {
                // : <ident-token> | : <function-token> <any-value> )
                if(!is_delimeter(":", lookahead)) {
                    return 0;
                }
                if(has_token_id(css_token::id::ident, lookahead + 1)) {
                    return 2;
                }
                if(is_function(lookahead + 1)) {
                    return 3;
                }
                return 0;
            }
            void consume_pseudo_class_selector() {
                // <pseudo-class-selector> = : <ident-token> | : <function-token> <any-value> )
                std::string pc_name;
                if(is_delimeter(":") && has_token_id(css_token::id::ident, 1)) {
                    pc_name = std::get<css_token_ptr>(m_la[1])->get_string_utf8();
                    advance(2);
                } else if(is_delimeter(":") && is_function(1)) {
                    pc_name = std::get<css_token_ptr>(m_la[1])->get_string_utf8();
                    // XXX this may be wrong. Need examples and testing.
                    advance(3);
                } else {
                    throw parse_error("Error in pseudo class selector definition.");
                }
                auto pc_sel = std::make_shared<pseudo_class_selector>(pc_name);
                m_live_selectors.top()->add_selector(pc_sel);
            }
            int is_wq_name(int lookahead = 0) {
                // <wq-name> = <ns-prefix>? <ident-token>
                int tokens = 0;
                if(has_token_id(css_token::id::ident) || (tokens = is_namespace_prefix(lookahead) && has_token_id(css_token::id::ident, lookahead + 1))) {
                    return tokens + 1;
                }
                return tokens;
            }
            qualified_name consume_wq_name() {
                // <wq-name> = <ns-prefix>? <ident-token>
                std::string ns_prefix;
                if(is_namespace_prefix()) {
                    ns_prefix = consume_namespace_prefix();
                }
                qualified_name result{ ns_prefix, std::get<css_token_ptr>(m_la[0])->get_string_utf8() };
                advance();
                return result;
            }
            int is_type_selector(int lookahead = 0) {
                // <wq-name> | <ns-prefix>? '*'
                int tokens = 0;
                if((tokens = is_wq_name(lookahead)) != 0) {
                    return tokens; 
                }
                if(is_namespace_prefix(lookahead) && is_delimeter("*", lookahead + 1)) {
                    return 2;
                }
                if(is_delimeter("*", lookahead)) {
                    return 1;
                }
                return 0;
            }
            void consume_type_selector() {
                // <wq-name> | <ns-prefix>? '*'
                const int ns_tokens = is_namespace_prefix();
                if(ns_tokens > 0 && is_delimeter("*", ns_tokens + 1)) {
                    auto ns = consume_namespace_prefix();
                    auto usel = std::make_shared<universal_selector>();
                    usel->set_namespace(ns);
                    m_live_selectors.top()->add_selector(usel);
                    advance(1);
                } else if(is_wq_name()) {
                    auto tsel = std::make_shared<type_selector>();
                    tsel->set_qn(consume_wq_name());
                    m_live_selectors.top()->add_selector(tsel);
                } else if(is_delimeter("*")) {
                    auto usel = std::make_shared<universal_selector>();
                    m_live_selectors.top()->add_selector(usel);
                    advance();
                } else {
                    throw parse_error("No matching wq-name or '*' found.");
                }
            }
            int is_namespace_prefix(int lookahead = 0) {
                // <ns-prefix> = [ <ident-token> | '*' ]? '|'
                if(is_delimeter("|", lookahead)) {
                    return 1;
                }
                if((has_token_id(css_token::id::ident, lookahead) || is_delimeter("*", lookahead)) && is_delimeter("|", lookahead + 1)) {
                    return 2;
                }
                return 0;
            }
            std::string consume_namespace_prefix() {
                // <ns-prefix> = [ <ident-token> | '*' ]? '|'
                std::string result;
                if(has_token_id(css_token::id::ident)) {
                    result = std::get<css_token_ptr>(m_la[0])->get_string_utf8();
                    advance(1);
                } else if(is_delimeter("*")) {
                    result = "*";
                    advance(1);
                }
                if(!is_delimeter("|")) {
                    throw parse_error("Expected '|' delimeter for namespace prefix.");
                }
                advance();
                return result;
            }
            bool is_function(int lookahead = 0) {
                if(std::holds_alternative<parse::css_function_ptr>(m_la[lookahead])) {
                    return true;
                }
                return false;
            }
            bool has_token_id(css_token::id id, int lookahead = 0) {
                if(std::holds_alternative<css_token_ptr>(m_la[lookahead])
                    && *std::get<css_token_ptr>(m_la[lookahead]) == id) {
                    return true;
                }
                return false;
            }
            bool is_delimeter(const std::string& delim, int lookahead = 0) {
                if(has_token_id(css_token::id::delimiter, lookahead) 
                    && std::get<css_token_ptr>(m_la[lookahead])->get_string_utf8() == delim) {
                    return true;
                }
                return false;
            }
            bool is_comma(int lookahead = 0) {
                if(std::holds_alternative<css_token_ptr>(m_la[lookahead])) {
                    auto tokenp = std::get<css_token_ptr>(m_la[lookahead]);
                    if(*tokenp == css_token::id::comma 
                        || (*tokenp == css_token::id::delimiter 
                            && tokenp->get_string_utf8() == ",")) {
                        return true;
                    }
                }
                return false;
            }
            void advance(size_t n = 1) {
                while(n-- != 0) {
                    m_la[0] = m_la[1];
                    m_la[1] = m_la[2];
                    m_la[2] = m_la[3];
                    m_la[3] = (m_it == m_end) ? m_eof_token : *m_it++;
                }
            }
        private:
            static inline parse::css_component_value m_eof_token{ parse::css_component_value{ std::make_shared<css_token>(css_token::id::token_eof, -1, -1) } };
            std::string m_selector_string;
            parse::css_component_value_list::const_iterator m_it;
            parse::css_component_value_list::const_iterator m_end;
            std::array<parse::css_component_value, 4> m_la{ m_eof_token, m_eof_token, m_eof_token, m_eof_token };
            // The selector we are currently building.
            selector_list m_selector_list;
            std::stack<selector_ptr> m_live_selectors;
        };

        selector_list parse_selectors(const parse::css_rule& r)
        {
            selector_helper helper;
            return helper.parse(r.prelude);
        }

        bool parse_rules_to_stylesheet(stylesheet& ss, parse::css_rule_list& rules)
        {
            bool result{ false };
            for(auto& r : rules) {
                if(r.type == parse::css_rule_type::at) {
                    // XXX
                } else if(r.type == parse::css_rule_type::qualified) {
                    auto selectors = parse_selectors(r);
                    auto sr = std::make_shared<style_rule>();
                    sr->set_selector(selectors);
                    sr->calculate_specificity();
                    sr->set_properties(r.parse_declarations());
                    ss.add_rule(sr);
                    result = true;
                } else if(r.type == parse::css_rule_type::nested_declaration) {
                    // XXXX
                }
            }

            return result;
        }

    }

    std::optional<stylesheet> parse_stylesheet(std::string_view title, std::string_view utf8)
    {
        // Consume a stylesheet’s contents from input, and return the result. 
        parse::parse_helper_css2 helper{ css_tokenizer(utf8) };

        auto rules = helper.consume_stylesheet();
        if(rules.empty()) {
            return{ };
        }

        stylesheet ss{ title };

        if(!syntax::parse_rules_to_stylesheet(ss, rules)) {
            spdlog::warn("no rules were parsed to stylesheet.");
            return{ };
        }

        return ss;
    }

}

TEST(css_parser, css_stylesheet_parse_test)
{
    using namespace css;
    auto ss = parse_stylesheet("test", "body \n{ color: #ff00ff; \n}");
    EXPECT_EQ(ss.has_value(), true);
    EXPECT_EQ(ss.value().title(), "test");
}

TEST(css_parser, css_basic_parse_test)
{
    using namespace css::parse;
    parse_helper helper{ css::css_tokenizer("h1{ color: #ffff00; }") };
    auto rule = helper.consume_qualified_rule();
    EXPECT_EQ(rule.has_value(), true);
    EXPECT_EQ(rule.value().type, css_rule_type::qualified);
    EXPECT_EQ(rule.value().declarations.size(), 1);
    EXPECT_EQ(rule.value().declarations[0].name, "color");
    EXPECT_EQ(std::holds_alternative<css::css_token_ptr>(rule.value().declarations[0].value[0]), true);
    auto color_value = std::get<css::css_token_ptr>(rule.value().declarations[0].value[0]);
    EXPECT_EQ(color_value->token_id(), css::css_token::id::hash);
    auto& prelude = rule.value().prelude;
    EXPECT_EQ(prelude.size(), 1);
    EXPECT_EQ(std::holds_alternative<css::css_token_ptr>(prelude[0]), true);
    auto tok = std::get<css::css_token_ptr>(prelude[0]);
    EXPECT_EQ(tok->get_string_utf8(), "h1");
}

TEST(css_parser, css_at_rules_test)
{
    using namespace css::parse;
    parse_helper helper{ css::css_tokenizer("@namespace foo url(http://www.example.com);") };
    auto rule = helper.consume_at_rule();
    EXPECT_EQ(rule.has_value(), true);
    auto& at_rule = rule.value();
    EXPECT_EQ(at_rule.name, "namespace");
    EXPECT_EQ(at_rule.type, css_rule_type::at);
    EXPECT_EQ(at_rule.prelude.size(), 2);
    EXPECT_EQ(std::holds_alternative<css::css_token_ptr>(at_rule.prelude[0]), true);
    EXPECT_EQ(std::holds_alternative<css::css_token_ptr>(at_rule.prelude[1]), true);
    auto foo = std::get<css::css_token_ptr>(at_rule.prelude[0]);
    EXPECT_EQ(foo->token_id(), css::css_token::id::ident);
    EXPECT_EQ(foo->get_string_utf8(), "foo");
    auto url = std::get<css::css_token_ptr>(at_rule.prelude[1]);
    EXPECT_EQ(url->token_id(), css::css_token::id::url);
}

TEST(css_parser, selector_parse_test)
{
    using namespace css;
    using namespace css::syntax;

    struct test_set { std::string str; size_t expected_size; };

    std::vector<test_set> test_selector_strings{
        { "h1, h2, h3", 3 },
        { "h1 h2 h3", 1 },
        { "*.pastoral", 1 },
        { "h1 > h2 > h3", 1 },
    };

    for(auto& sel_str : test_selector_strings) {
        parse::parse_helper phelper{ css_tokenizer(sel_str.str) };
        auto cv_list1 = phelper.consume_component_value_list();

        selector_helper helper;
        auto selector_list = helper.parse(cv_list1);
        for(auto selp : selector_list) {
            spdlog::warn("XXX {}", selp->to_string());
        }
        EXPECT_EQ(selector_list.size(), sel_str.expected_size);
    }
}

TEST(css_parser, match_tag_tests)
{
    using namespace css;
    using namespace css::syntax;

    parse::parse_helper phelper{ css_tokenizer("h1, h2, h3") };
    selector_helper shelper;
    auto selector_list = shelper.parse(phelper.consume_component_value_list());
    EXPECT_EQ(selector_list.size(), 3);
    EXPECT_EQ(selector_list[0]->match_tag("h1"), true);
    EXPECT_EQ(selector_list[0]->match_tag("h2"), false);
    EXPECT_EQ(selector_list[0]->match_tag("h3"), false);
    EXPECT_EQ(selector_list[1]->match_tag("h1"), false);
    EXPECT_EQ(selector_list[1]->match_tag("h2"), true);
    EXPECT_EQ(selector_list[1]->match_tag("h3"), false);
    EXPECT_EQ(selector_list[2]->match_tag("h1"), false);
    EXPECT_EQ(selector_list[2]->match_tag("h2"), false);
    EXPECT_EQ(selector_list[2]->match_tag("h3"), true);
}

TEST(css_parser, match_tag_tests2)
{
    using namespace css;
    using namespace css::syntax;

    // this needs to match h3 as a descendent of p and div as a descendent of em. 
    // in html this would look like <p><div><em</em></div></p>
    parse::parse_helper phelper{ css_tokenizer("p div em") };
    selector_helper shelper;
    auto selector_list = shelper.parse(phelper.consume_component_value_list());
    fmt::println("{}", selector_list[0]->to_string());
    EXPECT_EQ(selector_list.size(), 1);
    EXPECT_EQ(selector_list[0]->match_tag("p"), false);
    EXPECT_EQ(selector_list[0]->match_tag("div"), false);
    EXPECT_EQ(selector_list[0]->match_tag("em"), false);
}
