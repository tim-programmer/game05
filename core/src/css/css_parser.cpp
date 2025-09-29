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
            colon_expected,
            function_or_ident_expected,
            right_parenthesis_expected,
            right_bracket_expected,
            left_brace_expected,
            right_brace_expected,
            unexpected_token,
            semicolon_expected,
            whitespace_expected,
            equals_expected,
        };

        // forward declarations
        struct css_rule;
        using css_rule_list = std::vector<css_rule>;

        // static std::string cv_to_string(const css_component_value& cv);

        // std::string cv_to_string(const css_component_value& cv) {
        //     std::string value_str;
        //     if(std::holds_alternative<css_function_ptr>(cv)) {
        //         value_str += std::get<css_function_ptr>(cv)->to_string() + " ";
        //     } else if(std::holds_alternative<css_simple_block_ptr>(cv)) {
        //         value_str += std::get<css_simple_block_ptr>(cv)->to_string() + " ";
        //     } else { 
        //         value_str += std::get<css_token_ptr>(cv)->to_string() + " ";
        //     }
        //     return value_str;
        // }

        // std::string css_function::to_string() {
        //     std::string value_str;
        //     for(auto& v : value) {
        //         value_str += " " + cv_to_string(v);
        //     }
        //     return fmt::format("{}: {}", name, value_str);
        // }

        // std::string css_simple_block::to_string() {
        //     std::string value_str;
        //     for(auto& v : value) {
        //         value_str += " " + cv_to_string(v);
        //     }
        //     return fmt::format("{}: {}", association, value_str);
        // }

        // std::vector<css_number> parse_cv_list_to_numbers(const css_component_value_list& cv_list, bool allow_solidus)
        // {
        //     std::vector<css_number> result;
        //     for(auto &value : cv_list) {
        //         if(std::holds_alternative<css_token_ptr>(value)) {
        //             auto tokenp = std::get<css_token_ptr>(value);
        //             const auto& tok_str = tokenp->get_string_utf8();
        //             if(*tokenp == css_token::id::delimiter) {
        //                 if(tok_str == "," || (allow_solidus && tok_str == "/")) {
        //                     // legitimate seperator
        //                 } else {
        //                     throw parse_error("While parsing component value list, unexpected delimeter. {}", tokenp, tok_str);
        //                 }
        //             } else if(*tokenp == css_token::id::number) {
        //                 result.emplace_back(css_number::from_float(tokenp->numeric_value()));
        //             } else if(*tokenp == css_token::id::percentage) {
        //                 result.emplace_back(css_number::from_percent(tokenp->numeric_value()));
        //             }
        //         } else {
        //             throw parse_error("While parsing component value list expected a token.");
        //         }
        //     }

        //     return result;
        // }

        struct declaration 
        {
            std::string m_property_name;
            std::vector<css_token_list> m_tokens;
            bool m_priority{ false };
            core::code_location m_location;
            std::string to_string(int indent = 0) const {
                // std::string indent_str(static_cast<size_t>(indent), ' ');
                (void) indent;
                std::string token_str;
                for(auto& toklist : m_tokens) {
                    for(auto& tok : toklist) {
                        token_str += fmt::format("{:s}", *tok);
                    }
                }
                return fmt::format("[{},{}] {} : {} {}", m_location.first, m_location.second, m_property_name, token_str, m_priority ? "!important" : "");
            }
        };
        using declaration_ptr = std::shared_ptr<declaration>;

        struct css_rule {
            enum class rtype { none, at, style };
            rtype m_type{ rtype::none };
            std::string m_name;
            selector_list m_selectors;
            void calculate_specicifity() noexcept {
                for(auto& cpd_sel : m_selectors) {
                    cpd_sel.calculate_specicifity();
                }
            }
            std::vector<declaration_ptr> m_declarations;
            void add_declaration(declaration_ptr declp) { m_declarations.emplace_back(declp); }
            // property parse_declarations() const {
            //     property p;
            //     for(auto& decl : declarations) {
            //         //parse_property(p, decl.name, decl.value, decl.important);
            //     }
            //     return p;
            // }
            std::string rtype_to_string(rtype type) const noexcept
            {
                switch(type) {
                    case rtype::none:   return "invalid";
                    case rtype::at:     return "at(@)";
                    case rtype::style:  return "style";
                }
                return "unknown (this is a programming bug)";
            }
            std::string to_string(int indent = 0) const {
                std::string indent_str(static_cast<size_t>(indent), ' ');
                std::string decls;
                if(!m_declarations.empty()) {
                    decls = fmt::format("\n{}Declarations:\n", indent_str);
                    for(auto& decl : m_declarations) {
                        decls += decl->to_string(indent + 2);
                    }
                }
                return fmt::format("{}name: {}; type: {}, {}\n", indent_str, m_name, rtype_to_string(m_type), decls);
            }
        };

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
                    if(*la == css_token::id::token_eof) {
                        return result;
                    } else if(*la == css_token::id::rbrace) {
                        consume_token();
                        consume_whitespace();
                    } else if(*la == css_token::id::at) {
                        log_throw("Not dealing with @ rules.");
                    } else if(*la == css_token::id::cdc || *la == css_token::id::cdo) {
                        consume_token();
                    } else if(*la == css_token::id::whitespace) {
                        consume_whitespace();
                    } else {
                        auto rule = consume_ruleset();
                        if(rule.has_value()) {
                            rule->calculate_specicifity();
                            result.emplace_back(rule.value());
                        } else {
                            spdlog::error("parsing error: {}", rule.error());
                        }
                    }
                }

                return { };
            }

            std::expected<css_rule, css_parse_error> consume_ruleset()
            {
                // ruleset ::= selector [ ',' S* selector ]* '{' S* declaration? [ ';' S* declaration? ]* '}' S*
                css_rule rule;
                selector_list slist;
                rule.m_type = css_rule::rtype::style;

                while(true) {
                    // grab the location from current token.
                    auto select = consume_selector();
                    if(select.has_value()) {
                        slist.emplace_back(select.value());

                        consume_whitespace();
                        if(*next_token() == css_token::id::comma) {
                            consume_token();
                            consume_whitespace();
                        } else {
                            rule.m_selectors = slist;
                            break;
                        }
                    } else {
                        // failed to parse, report and move on since rules invalid
                        return std::unexpected(select.error());
                    }
                }

                consume_whitespace();
                if(*next_token() == css_token::id::lbrace) {
                    consume_token();
                    consume_whitespace();
                    while(*next_token() != css_token::id::rbrace) {
                        auto decl = consume_declaration();
                        if(decl.has_value()) {
                            rule.add_declaration(decl.value());
                        }
                        if(*next_token() == css_token::id::semicolon) {
                            consume_token();
                            consume_whitespace();
                        } else {
                            return std::unexpected(css_parse_error::semicolon_expected);
                        }
                    }
                } else {
                    return std::unexpected(css_parse_error::left_brace_expected);
                }

                return rule;
            }

            std::expected<declaration_ptr, css_parse_error> consume_declaration()
            {
                // declaration ::= property ':' S* expr prio?
                // property    ::= IDENT S*
                auto la = next_token();
                std::string property_name;
                bool priority{ false };
                std::vector<css_token_list> contents;
                if(*la == css_token::id::ident) {
                    property_name = la->get_string_utf8();
                    const core::code_location loc = la->location();
                    consume_token();
                    consume_whitespace();
                    la = next_token();
                    if(*la == css_token::id::colon) {
                        consume_token();
                        consume_whitespace();
                        auto expr = consume_expression();
                        if(expr.has_value()) {
                            contents = expr.value();
                        } else {
                            return std::unexpected(expr.error());
                        }
                        priority = consume_priority();

                        auto decl = std::make_shared<declaration>();
                        decl->m_property_name = property_name;
                        decl->m_location = loc;
                        decl->m_tokens = contents;
                        decl->m_priority = priority;
                        return decl;
                    } else {
                        return std::unexpected(css_parse_error::colon_expected);
                    }
                } else {
                    return std::unexpected(css_parse_error::ident_expected);
                }
            }

            std::expected<std::vector<css_token_list>, css_parse_error> consume_expression()
            {
                std::vector<css_token_list> tokens;
                // expr        ::= term [ operator? term ]*
                // term        ::= unary_operator? 
                //                 [ NUMBER S* | PERCENTAGE S* | LENGTH S* | EMS S* | EXS S* | ANGLE S* | TIME S* | FREQ S* ] 
                //                 | STRING S* | IDENT S* | URI S* | hexcolor | function
                // function    ::= FUNCTION S* expr ')' S*
                // hexcolor    ::= HASH S*
                // operator    ::= '/' S* | ',' S*
                // unary_operator ::= '-' | '+'
                auto term = consume_term();
                if(!term.has_value()) {
                    return std::unexpected(term.error());
                }
                tokens.insert(tokens.end(), term.value().cbegin(), term.value().cend());

                while(true) {
                    auto la = next_token();
                    // Optional operator
                    if(*la == css_token::id::comma || (*la == css_token::id::delimiter && la->get_string_utf8() == "/")) {
                        consume_token();
                        consume_whitespace();
                    }
                    term = consume_term();
                    if(term.has_value()) {
                        tokens.insert(tokens.end(), term.value().cbegin(), term.value().cend());
                    } else {
                        return tokens;
                    }
                }
            }

            std::expected<std::vector<css_token_list>, css_parse_error> consume_term()
            {
                std::vector<css_token_list> tokens;
                auto la = next_token();

                // optional unary_operator
                if(*la == css_token::id::delimiter && (la->get_string_utf8() == "+" || la->get_string_utf8() == "-")) {
                    css_token_list tokl{ la };
                    tokens.emplace_back(tokl);
                    consume_token();
                    consume_whitespace();
                }

                if(*la == css_token::id::number || *la == css_token::id::percentage || *la == css_token::id::dimension) {
                    css_token_list tokl{ la };
                    tokens.emplace_back(tokl);
                    consume_token();
                    consume_whitespace();
                } else if(*la == css_token::id::string || *la == css_token::id::ident || *la == css_token::id::url) {
                    css_token_list tokl{ la };
                    tokens.emplace_back(tokl);
                    consume_token();
                    consume_whitespace();
                } else if(*la == css_token::id::hash) {
                    css_token_list tokl{ la };
                    tokens.emplace_back(tokl);
                    consume_token();
                    consume_whitespace();
                } else if(*la == css_token::id::function) {
                    // function ::= FUNCTION S* expr ')' S*
                    css_token_list fn_toks;
                    fn_toks.emplace_back(la);
                    consume_token();
                    consume_whitespace();
                    auto expr = consume_expression();
                    if(expr.has_value()) {
                        for(auto& elist : expr.value()) {
                            for(auto& e : elist) {
                                fn_toks.emplace_back(e);
                            }
                        }
                    } else {
                        return std::unexpected(expr.error());
                    }
                    if(*next_token() != css_token::id::rparens) {
                        return std::unexpected(css_parse_error::right_parenthesis_expected);
                    }
                    consume_whitespace();
                    tokens.emplace_back(fn_toks);
                } else {
                    return std::unexpected(css_parse_error::unexpected_token);
                }
                return tokens;
            }

            bool consume_priority()
            {
                auto la = next_token();
                if(*la == css_token::id::delimiter && la->get_string_utf8() == "!") {
                    consume_token();
                    consume_whitespace();
                    la = next_token();
                    if(*la == css_token::id::ident && ascii_str_to_lower(la->get_string_utf8()) == "important") {
                        consume_token();
                        consume_whitespace();
                        return true;
                    }
                }
                consume_whitespace();
                return false;
            }

            std::expected<selector_ptr, bool> consume_combinator()
            {
                auto la = next_token();
                const core::code_location loc = la->location();
                selector_combinator combinator{ selector_combinator::none };
                if(*la == css_token::id::whitespace && *next_token(1) == css_token::id::ident) {
                    consume_whitespace();
                    combinator = selector_combinator::descendent;
                } else if(*la == css_token::id::delimiter) {
                    auto& str = la->get_string_utf8();
                    if(str == "+") {
                        combinator = selector_combinator::next;
                        consume_token();
                        consume_whitespace();
                    } else if(str == ">") {
                        combinator = selector_combinator::child;
                        consume_token();
                        consume_whitespace();
                    } else if(str == "~") {
                        combinator = selector_combinator::subsequent;
                        consume_token();
                        consume_whitespace();
                    }
                }

                if(combinator == selector_combinator::none) {
                    return std::unexpected(false);
                }

                auto combi = std::make_shared<selector>(combinator);
                combi->set_location(loc);
                return combi;
            }

            std::expected<selector_ptr, css_parse_error> consume_sub_simple_selector()
            {
                auto la = next_token();
                if(*la == css_token::id::hash) {
                    auto selp = std::make_shared<selector>(selector_type::sId, la->get_string_utf8());
                    selp->set_location(la->location());
                    consume_token();
                    return selp;
                } else if(*la == css_token::id::delimiter && la->get_string_utf8() == ".") {
                    core::code_location loc = la->location();
                    consume_token();
                    la = next_token();
                    if(*la != css_token::id::ident) {
                        return std::unexpected(css_parse_error::ident_expected);
                    }
                    auto selp = std::make_shared<selector>(selector_type::sClass, la->get_string_utf8());
                    selp->set_location(loc);
                    consume_token();
                    return selp;
                } else if(*la == css_token::id::colon) {
                    // pseudo := ':' [ IDENT | FUNCTION S* [IDENT S*]? ')' ]
                    consume_token();
                    la = next_token();
                    if(*la == css_token::id::ident) {
                        auto selp = std::make_shared<selector>(selector_type::sPseudo, la->get_string_utf8());
                        selp->set_location(la->location());
                        consume_token();
                        return selp;
                    } else if(*la == css_token::id::function) {
                        std::string fn_name = la->get_string_utf8();
                        const core::code_location loc = la->location();
                        std::string value;
                        consume_token();
                        consume_whitespace();
                        la = next_token();
                        if(*la == css_token::id::ident) {
                            value = la->get_string_utf8();
                            consume_token();
                            consume_whitespace();
                            la = next_token();
                        }
                        auto selp = std::make_shared<selector>(selector_type::sPseudo, fn_name, value);
                        selp->set_location(loc);
                        if(*la != css_token::id::rparens) {
                            return std::unexpected(css_parse_error::right_parenthesis_expected);
                        }
                        consume_token();
                        return selp;
                    } else {
                        return std::unexpected(css_parse_error::function_or_ident_expected);
                    }
                } else if(*la == css_token::id::lbracket) {
                    // '[' S* IDENT S* [ [ '=' | INCLUDES | DASHMATCH ] S* [ IDENT | STRING ] S* ]? ']'
                    std::string attr_name;
                    std::string attr_value;
                    selector_attr_match match{ selector_attr_match::none };
                    consume_token();
                    consume_whitespace();
                    la = next_token();
                    const core::code_location loc = la->location();
                    if(*la == css_token::id::ident) {
                        attr_name = la->get_string_utf8();
                        consume_token();
                        consume_whitespace();
                        la = next_token();
                    }
                    if(*la == css_token::id::delimiter) {
                        auto d = la->get_string_utf8();
                        consume_token();
                        if(d == "=") {
                            match = selector_attr_match::exact;
                        } else if(d == "~" || d == "|" || d == "^" || d == "$" || d == "*") {
                            la = next_token();
                            if(*la == css_token::id::delimiter && la->get_string_utf8() == "=") {
                                consume_token();
                                if(d == "~") {  
                                    match = selector_attr_match::include;
                                } else if(d == "|") {
                                    match = selector_attr_match::dash;
                                } else if(d == "^") {
                                    match = selector_attr_match::prefix;
                                } else if(d == "$") {
                                    match = selector_attr_match::suffix;
                                } else if(d == "*") {
                                    match = selector_attr_match::substring;
                                }
                            } else {
                                return std::unexpected(css_parse_error::equals_expected);
                            }
                        } else {
                            return std::unexpected(css_parse_error::unexpected_token);
                        }
                    }
                    consume_whitespace();
                    la = next_token();
                    if(*la == css_token::id::ident || *la == css_token::id::string) {
                        attr_value = la->get_string_utf8();
                        consume_token();
                        consume_whitespace();
                        la = next_token();
                    }

                    if(*la != css_token::id::rbracket) {
                        return std::unexpected(css_parse_error::right_bracket_expected);
                    }
                    consume_token();
                    auto selp = std::make_shared<selector>(attr_name, match, attr_value);
                    selp->set_location(loc);
                    return selp;
                }

                return nullptr;
            }

            std::expected<compound_selector, css_parse_error> consume_simple_selector()
            {
                // simple_selector ::= element_name [ HASH | class | attrib | pseudo ]* | [ HASH | class | attrib | pseudo ]+

                // element_name
                compound_selector slist;
                auto la = next_token();
                if(*la == css_token::id::ident) {
                    // element_name ::= IDENT | '*'
                    auto selp = std::make_shared<selector>(selector_type::sTag, la->get_string_utf8());
                    selp->set_location(la->location());
                    slist.emplace_back(selp);
                    consume_token();
                } else if(*la == css_token::id::delimiter && la->get_string_utf8() == "*") {
                    auto selp = std::make_shared<selector>(selector_type::sUniversal);
                    selp->set_location(la->location());
                    slist.emplace_back(selp);
                    consume_token();
                }
                
                while(true) {
                    auto ss = consume_sub_simple_selector();
                    if(ss.has_value()) {
                        if(ss.value() == nullptr && slist.empty()) {
                            // if there is no element name we need at least other sub-selector definition.
                            return std::unexpected(css_parse_error::selector_expected);
                        }
                        if(ss.value() != nullptr) {
                            slist.emplace_back(ss.value());
                        } else {
                            return slist;
                        }
                    } else {
                        return std::unexpected(ss.error());
                    }
                }
                return std::unexpected(css_parse_error::unexpected_token);
            }

            std::expected<compound_selector, css_parse_error> consume_selector()
            {
                // selector ::= simple_selector [ combinator selector | S+ [ combinator? selector ]? ]?
                compound_selector slist;

                auto sslist = consume_simple_selector();
                if(sslist.has_value()) {
                    slist.insert(slist.end(), sslist.value().cbegin(), sslist.value().cend());
                } else {
                    return std::unexpected(sslist.error());
                }
                
                auto combi = consume_combinator();
                if(combi.has_value()) {
                    slist.emplace_back(combi.value());
                    auto sslist = consume_selector();
                    if(sslist.has_value()) {
                        slist.insert(slist.end(), sslist.value().cbegin(), sslist.value().cend());
                    } else {
                        return std::unexpected(sslist.error());
                    }
                } else {
                    if(*next_token() == css_token::id::whitespace) {
                        consume_whitespace();
                        auto combi = consume_combinator();
                        if(combi.has_value()) {
                            slist.emplace_back(combi.value());
                        }
                        auto sslist = consume_selector();
                        if(sslist.has_value()) {
                            slist.insert(slist.end(), sslist.value().cbegin(), sslist.value().cend());
                        }
                    }
                }
                return slist;
            }

            css_token_ptr next_token(int n = 0) const noexcept
            {
                if((m_index + n) >= m_tokens.size()) {
                    static thread_local css_token_ptr css_eof_token = std::make_shared<css_token>(css_token::id::token_eof, 0, 0);
                    return css_eof_token;
                }
                auto tok = m_tokens[m_index + n];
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
        };

    } // namespace parse

    namespace syntax {

        bool parse_rules_to_stylesheet(stylesheet& ss, parse::css_rule_list& rules)
        {
            bool result{ false };
            for(auto& r : rules) {
                if(r.m_type == parse::css_rule::rtype::style) {
                    auto sr = std::make_shared<style_rule>();
                    sr->set_selectors(r.m_selectors);
                    //sr->set_declarations(r.parse_declarations());

                    ss.add_rule(sr);
                    result = true;
                } else {
                    spdlog::error("unsupported rule type {}", static_cast<size_t>(r.m_type));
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
    parse_helper_css2 helper{ css::css_tokenizer("h1{ color: #ffff00; }") };
    auto rule = helper.consume_ruleset();
    EXPECT_EQ(rule.has_value(), true);
    const auto& rule_value = rule.value();
    EXPECT_EQ(rule_value.m_type, css_rule::rtype::style);
    const auto& decls = rule_value.m_declarations;
    EXPECT_EQ(decls.size(), 1);
    const auto& color_decl = decls[0];
    EXPECT_EQ(color_decl->m_property_name, "color");
    EXPECT_EQ(color_decl->m_tokens.size(), 1);
    EXPECT_EQ(color_decl->m_tokens[0].size(), 1);
    auto& tok = color_decl->m_tokens[0][0];
    EXPECT_EQ(tok->token_id(), css::css_token::id::hash);
    EXPECT_EQ(tok->get_string_utf8(), "ffff00");

    EXPECT_EQ(rule_value.m_selectors.size(), 1);
    EXPECT_EQ(rule_value.m_selectors[0].front()->type_id(), css::selector_type::sTag);
    EXPECT_EQ(rule_value.m_selectors[0].front()->name(), "h1");
}

// TEST(css_parser, css_at_rules_test)
// {
//     using namespace css::parse;
//     parse_helper_css2 helper{ css::css_tokenizer("@namespace foo url(http://www.example.com);") };
//     auto rule = helper.consume_at_rule();
//     EXPECT_EQ(rule.has_value(), true);
//     auto& at_rule = rule.value();
//     EXPECT_EQ(at_rule.name, "namespace");
//     EXPECT_EQ(at_rule.type, css_rule_type::at);
//     EXPECT_EQ(at_rule.prelude.size(), 2);
//     EXPECT_EQ(std::holds_alternative<css::css_token_ptr>(at_rule.prelude[0]), true);
//     EXPECT_EQ(std::holds_alternative<css::css_token_ptr>(at_rule.prelude[1]), true);
//     auto foo = std::get<css::css_token_ptr>(at_rule.prelude[0]);
//     EXPECT_EQ(foo->token_id(), css::css_token::id::ident);
//     EXPECT_EQ(foo->get_string_utf8(), "foo");
//     auto url = std::get<css::css_token_ptr>(at_rule.prelude[1]);
//     EXPECT_EQ(url->token_id(), css::css_token::id::url);
// }

TEST(css_parser, selector_parse_test)
{
    using namespace css;
    using namespace css::parse;
    using namespace css::syntax;

    struct test_set { std::string str; size_t expected_size; size_t size0; selector_specicifity spec; };

    std::vector<test_set> test_selector_strings{
        { "h1, h2, h3 {}", 3, 1, { 0, 0, 1 } },
        { "h1 h2 h3 {}", 1, 5, { 0, 0, 3 }  },
        { "*.pastoral {}", 1, 2, { 0, 1, 0 }  },
        { "h1 > h2 > h3 {}", 1, 5, { 0, 0, 3 }  },
        { "em[foo^=xyzzy][bar=xyzzy] {}", 1, 3, { 0, 2, 1 }  },
        { "#s23:not(FOO) {}", 1, 2, { 1, 1, 0 }  },
        { "*[DIR=\"rtl\"] {}", 1, 2, { 0, 1, 0 }  },
        { "p + div {}", 1, 3, { 0, 0, 2 }  },
        { "div#xyzzy.classic[x~=y]>em.byebyebye {}", 1, 7, { 1, 3, 2 } },
    };

    for(auto& sel_str : test_selector_strings) {
        parse::parse_helper_css2 helper{ css_tokenizer(sel_str.str) };
        auto rule = helper.consume_ruleset();
        EXPECT_EQ(rule.has_value(), true);
        const auto& rule_value = rule.value();
        rule->calculate_specicifity();

        const auto& spec0 = rule_value.m_selectors[0].specicifity();
        // spdlog::warn("XXX: {} ({},{},{})", sel_str.str, spec0[0], spec0[1], spec0[2]);
        
        EXPECT_EQ(rule_value.m_type, css_rule::rtype::style);
        EXPECT_EQ(rule_value.m_selectors.size(), sel_str.expected_size);
        EXPECT_EQ(rule_value.m_selectors.front().size(), sel_str.size0);
        for(size_t n = 0; n != std::tuple_size<selector_specicifity>::value; ++n) {
            EXPECT_EQ(spec0[n], sel_str.spec[n]);
        }
    }
}

TEST(css_parser, match_tag_tests)
{
    using namespace css;
    using namespace css::syntax;

    parse::parse_helper_css2 helper{ css_tokenizer("h1, h2, h3, div:hover {}") };
    auto rule = helper.consume_ruleset();
    EXPECT_EQ(rule.has_value(), true);
    rule->calculate_specicifity();
    const auto& selectors = rule.value().m_selectors;
    EXPECT_EQ(selectors.size(), 4);
    EXPECT_EQ(selectors[0].size(), 1);
    EXPECT_EQ(selectors[1].size(), 1);
    EXPECT_EQ(selectors[2].size(), 1);
    EXPECT_EQ(selectors[3].size(), 2);
    EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sTag, "h1"), true);
    EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sTag, "h2"), true);
    EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sTag, "h3"), true);
    EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sTag, "em"), false);
    EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sClass, "test1"), false);
    EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sId, "test2"), false);
    // I need to think more about this one.
    //EXPECT_EQ(compound_selector::match_by(selectors, selector_type::sPseudo, "div", "hover"), true);
    // since what is actually required is
    // ugly_selector_match match_list{ { selector_type::sTag, "div" }, { selector_type::sPseudo, "hover" } };
    // EXPECT_EQ(compound_selector::match_by(selectors, ugly_selector_match), true);
}
