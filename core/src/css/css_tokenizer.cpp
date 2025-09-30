#include <array>
#include <expected>
#include <limits>

#include <gtest/gtest.h>

#include "core_util.h"
#include "utf8_decode.h"

#include "css_tokenizer.h"

namespace css {

    /// @brief Symbol that indicates an end of input. Must be greater than the value of \c max_codepoint
    constexpr uint32_t eof_indicator  = std::numeric_limits<uint32_t>::max();
    /// @brief Maximum supported codepoint in this implementation.
    constexpr uint32_t max_codepoint  = 0x10ffff;
    /// @brief Codepoint use to replace surrogates in the input stream.
    constexpr uint32_t replacement_cp = 0xfffd;

    /// @brief The augmented codepoint contains the originating row and column of the
    /// first character in the source data that makes up the codepoint.
    /// This is used to track where tokens came from for diagnostic purposes.
    struct augmented_codepoint {
        augmented_codepoint() : cp(0xfffd), row(-1), col(-1) {}
        explicit augmented_codepoint(uint32_t c, int r, int x) : cp(c), row(r), col(x) {}
        uint32_t cp;
        int row;
        int col;
    };

    /// @brief The unicode codepoint is a newline or newline like character.
    /// Does not consumes the newline character.
    /// This function assumes the input was pre-processed to remove multiple runs of
    /// newline characters and replace them with a single newline.
    static bool is_newline(uint32_t m_la) noexcept
    {
        return m_la == '\n';
    }

    static bool is_whitespace(uint32_t cp) noexcept
    {
        return is_newline(cp) || cp == '\t' || cp == ' ';
    }

    static bool is_valid_escape(uint32_t cp1, uint32_t cp2) noexcept
    {
        if(cp1 != '\\') {
            return false;
        }
        if(is_newline(cp2)) {
            return false;
        }
        return true;
    }

    static bool is_hexdigit(uint32_t cp) noexcept
    {
        return (cp >= '0' && cp <= '9') || (cp >= 'a' && cp <= 'f') || (cp >= 'A' && cp <= 'F');
    }

    static bool is_surrogate(uint32_t cp) noexcept
    {
        // leading or trailing surrogate.
        return (cp >= 0xd800 && cp <= 0xdbff) || (cp >= 0xdc00 && cp <= 0xdfff);
    }

    static bool is_non_ascii_identifer(uint32_t cp) noexcept
    {
        return cp == 0xb7 
            || (cp >= 0xc0 && cp <= 0xd6) 
            || (cp >= 0xd8 && cp <= 0xf6) 
            || (cp >= 0xf8 && cp <= 0x37d) 
            || (cp >= 0x37f && cp <= 0x1fff)
            || cp == 0x200c
            || cp == 0x200d
            || cp == 0x203f
            || cp == 0x2040
            || (cp >= 0x2070 && cp <= 0x218f)
            || (cp >= 0x2c00 && cp <= 0x2fef)
            || (cp >= 0x3001 && cp <= 0xd7ff)
            || (cp >= 0xf900 && cp <= 0xfdcf)
            || (cp >= 0xfdf0 && cp <= 0xfffd)
            || (cp >= 0x10000 && cp <= max_codepoint)
        ;
    }

    static bool is_letter(uint32_t cp) noexcept
    {
        return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z');
    }

    static bool is_digit(uint32_t cp) noexcept
    {
        return (cp >= '0' && cp <= '9');
    }

    static bool is_ident_start_codepoint(uint32_t cp) noexcept
    {
        return cp == '_' || is_letter(cp) || is_non_ascii_identifer(cp);
    }

    static bool is_ident_codepoint(uint32_t cp) noexcept
    {
        return cp == '-' || is_digit(cp) || is_ident_start_codepoint(cp);
    }

    static bool is_ident_sequence(uint32_t cp1, uint32_t cp2, uint32_t cp3)
    {
        if(cp1 == '-') {
            return is_ident_start_codepoint(cp2) || cp2 == '-' || is_valid_escape(cp2, cp3);
        }
        return is_ident_start_codepoint(cp1) || is_valid_escape(cp1, cp2);
    }

    static bool is_non_printable(uint32_t cp) noexcept
    {
        return (cp >= 0 && cp <= 8) || cp == 11 || (cp >= 0xe && cp <= 0x1f) || cp == 0x7f;
    }

    static uint32_t decode_hexdigit(uint32_t cp)
    {
        if(cp >= '0' && cp <= '9') {
            return cp - '0';
        } else if(cp >= 'a' && cp <= 'f') {
            return cp - 'a' + 10;;
        } else if(cp >= 'A' && cp <= 'F') {
            return cp - 'A' + 10;;
        }
        log_throw("decode_hexdigit called on codepoint that is not a hex character. logic error. {}", cp);
        return 0;
    }

    class tokenizer_helper
    {
    public:
        tokenizer_helper() = delete;
        explicit tokenizer_helper(const codepoint_stream& input_stream) {
            // Create an augmented code stream with row and column values.
            int col = 1;
            int row = 1;
            bool was_cr{ false };
            bool was_newline{ false };
            augmented_codepoint acp_newline{ '\n', -1, -1 };
            // Tokenisation steps
            // pre-process thee input stream
            // https://drafts.csswg.org/css-syntax/#input-preprocessing
            for(auto cp : input_stream) {
                augmented_codepoint acp{ cp, row, col };
                
                if(cp == 0 || is_surrogate(cp)) {
                    if(was_newline) {
                        was_newline = false;
                        m_input.emplace_back(acp_newline);
                    }
                    acp.cp = replacement_cp;
                    ++col;
                } else if(cp == '\n' || cp == '\r' || cp == '\f') {
                    if(cp == '\r') {
                        was_cr = true;
                    } else if(was_cr && cp == '\n') {
                        // treat \r\n sequence as a single newline
                        was_cr = false;
                        continue;
                    } else {
                        was_cr = false;
                    }
                    // Save the newline row and column
                    acp_newline.row = row;
                    acp_newline.col = col;

                    col = 1;
                    ++row;
                    was_newline = true;
                } else {
                    if(was_newline) {
                        was_newline = false;
                        m_input.emplace_back(acp_newline);
                    }
                    m_input.emplace_back(acp);
                    ++col;
                }
            }

            m_it = m_input.cbegin();
            m_end = m_input.cend();

            // grab four tokens of look-ahead
            m_la[0] = *m_it;
            m_la[1] = augmented_codepoint{ eof_indicator, -1, -1 };
            m_la[2] = augmented_codepoint{ eof_indicator, -1, -1 };
            m_la[3] = augmented_codepoint{ eof_indicator, -1, -1 };

            if(++m_it != m_end) {
                m_la[1] = *m_it++;
                if(m_it != m_end) {
                    m_la[2] = *m_it++;
                    if(m_it != m_end) {
                        m_la[3] = *m_it++;
                    }
                }
            }
        }

        void advance(size_t count = 1) noexcept {
            while(count-- != 0) {
                // shuffle look ahead.
                m_la[0] = m_la[1];
                m_la[1] = m_la[2];
                m_la[2] = m_la[3];
                m_la[3] = (m_it != m_end) ? *m_it : augmented_codepoint{ eof_indicator, -1, -1 };
                ++m_it;
            }
        }

        uint32_t lookahead(int n) {
            return m_la[n].cp;
        }

        /// @brief Assumes we have already consumed the reverse solidus from the input stream.
        /// @return The codepoint parsed from the input.
        uint32_t consume_escaped_cp() {
            if(is_hexdigit(lookahead(0))) {
                uint32_t cp = decode_hexdigit(lookahead(0));
                advance();

                size_t max_consumption = 5;
                while(max_consumption-- != 0) {
                    if(is_hexdigit(lookahead(0))) {
                        cp = (cp << 4) | decode_hexdigit(lookahead(0));
                        advance();
                    } else if(is_whitespace(lookahead(0))) {
                        advance();
                        max_consumption = 0;
                    }
                }
                
                if(cp == 0 || is_surrogate(cp) || cp > max_codepoint) {
                    return replacement_cp;
                }
                return cp;
            } else if(lookahead(0) == eof_indicator) {
                // parse error
                spdlog::warn("consume_escaped_cp eof found while parsing escaped codepoint.");
                return replacement_cp;
            }
            return lookahead(0);
        }

        codepoint_stream consume_ident_sequence() {
            codepoint_stream result;
            bool processing{ true };
            while(processing) {
                if(is_valid_escape(lookahead(0), lookahead(1))) {
                    advance();
                    result.emplace_back(consume_escaped_cp());
                } else if(is_ident_codepoint(lookahead(0))) {
                    result.emplace_back(lookahead(0));
                    advance();
                } else {
                    processing = false;
                }
            }
            return result;
        }

        double consume_number() {
            std::string number_str;
            if(lookahead(0) == '-' || lookahead(0) == '+') {
                number_str += lookahead(0);
                advance();
            }

            while(is_digit(lookahead(0))) {
                number_str += static_cast<char>(lookahead(0));
                advance();
            }

            if(lookahead(0) == '.' && is_digit(lookahead(1))) {
                number_str += static_cast<char>(lookahead(0));
                advance();
                while(is_digit(lookahead(0))) {
                    number_str += static_cast<char>(lookahead(0));
                    advance();
                }
            }

            if(lookahead(0) == 'e' || lookahead(0) == 'E') {
                if(is_digit(lookahead(1))) {
                    number_str += static_cast<char>(lookahead(0));
                    advance();
                    while(is_digit(lookahead(0))) {
                        number_str += static_cast<char>(lookahead(0));
                        advance();
                    }
                } else if((lookahead(1) == '+' || lookahead(1) == '-') && is_digit(lookahead(2))) {
                    number_str += static_cast<char>(lookahead(0));
                    number_str += static_cast<char>(lookahead(1));
                    advance(2);
                    while(is_digit(lookahead(0))) {
                        number_str += static_cast<char>(lookahead(0));
                        advance();
                    }
                }
            }
            
            return std::stod(number_str);
        }

        css_token_ptr consume_numeric_token() {
            css_token_ptr numeric_token = std::make_shared<css_token>(css_token::id::number, m_la[0].row, m_la[0].col);
            numeric_token->set_numeric_value(consume_number());
            if(is_ident_sequence(lookahead(0), lookahead(1), lookahead(2))) {
                numeric_token->m_id = css_token::id::dimension;
                numeric_token->set_string_value(consume_ident_sequence());
            } else if(lookahead(0) == '%') {
                advance();
                numeric_token->m_id = css_token::id::percentage;
            }

            return numeric_token;
        }

        void consume_bad_url_remnants() {
            do {
                if(lookahead(0) == ')' || lookahead(0) == eof_indicator) {
                    advance();
                    return;
                } else if(is_valid_escape(lookahead(0), lookahead(1))) {
                    consume_escaped_cp();
                }
            } while(1);
        }

        css_token_ptr consume_url_token() {
            codepoint_stream string_value;
            css_token_ptr result = std::make_shared<css_token>(css_token::id::url, m_la[0].row, m_la[0].col);

            while(is_whitespace(lookahead(0))) {
                advance();
            }

            while(lookahead(0) != eof_indicator) {
                if(lookahead(0) == ')') {
                    advance();
                    result->set_string_value(string_value);
                    return result;
                } else if(is_whitespace(lookahead(0))) {
                    while(is_whitespace(lookahead(0))) {
                        advance();
                    }
                    
                    if(lookahead(0) == ')' || lookahead(0) == eof_indicator) {
                        if(lookahead(0) == eof_indicator) {
                            spdlog::warn("consume_url_token parse error in url, found eof.");
                        }
                        advance();
                        result->set_string_value(string_value);
                        return result;
                    }

                    consume_bad_url_remnants();
                    result->m_id = css_token::id::bad_url;
                    result->set_string_value(string_value);
                    return result;
                } else if(lookahead(0) == '"' || lookahead(0) == '\'' || lookahead(0) == '(' || is_non_printable(lookahead(0))) {
                    spdlog::warn("consume_url_token parse error in url, badly formatted url.");
                    consume_bad_url_remnants();
                    result->m_id = css_token::id::bad_url;
                    result->set_string_value(string_value);
                    return result;
                } else if(lookahead(0) == '\\') {
                    if(is_valid_escape(lookahead(0), lookahead(1))) {
                        string_value.emplace_back(consume_escaped_cp());
                    } else {
                        spdlog::warn("consume_url_token invalid character '\\' found in input.");
                        consume_bad_url_remnants();
                        result->m_id = css_token::id::bad_url;
                        result->set_string_value(string_value);
                        return result;
                    }
                } else {
                    string_value.emplace_back(lookahead(0));
                    advance();
                }
            }

            result->set_string_value(string_value);
            return result;
        }

        css_token_ptr consume_identlike_token() {
            auto result = consume_ident_sequence();
            if(result.size() >= 3)  {
                if((result[0] == 'u' || result[0] == 'U') && (result[1] == 'r' || result[1] == 'R') && (result[2] == 'l' || result[2] == 'L') && lookahead(0) == '(') {
                    advance();
                    while(is_whitespace(lookahead(0)) && is_whitespace(lookahead(1))) {
                        advance();
                    }
                    if(lookahead(0) == '\'' || lookahead(0) == '"') {
                        css_token_ptr token = std::make_shared<css_token>(css_token::id::function, m_la[0].row, m_la[0].col);
                        token->set_string_value(result);
                        return token;
                    }
                    if(is_whitespace(lookahead(0)) && (lookahead(1) == '\'' || lookahead(1) == '"')) {
                        css_token_ptr token = std::make_shared<css_token>(css_token::id::function, m_la[0].row, m_la[0].col);
                        token->set_string_value(result);
                        return token;
                    }
                    return consume_url_token();
                }
            } 
            
            if(lookahead(0) == '(') {
                advance();
                css_token_ptr token = std::make_shared<css_token>(css_token::id::function, m_la[0].row, m_la[0].col);
                token->set_string_value(result);
                return token;
            }
            css_token_ptr token = std::make_shared<css_token>(css_token::id::ident, m_la[0].row, m_la[0].col);
            token->set_string_value(result);
            return token;
        }

        void consume_comment() {
            while(1) {
                if(lookahead(0) == '*' && lookahead(1) == '/') {
                    advance(2);
                    return;
                } else if(lookahead(0) == eof_indicator) {
                    spdlog::warn("consume_comment tokenisation error. eof in comment.");
                    return;
                } else {
                    advance();
                }
            }
        }

        void consume_whitepace() {
            while(is_newline(lookahead(0)) || lookahead(0) == ' ' || lookahead(0) == '\t') {
                advance();
            }
        }

        css_token_ptr consume_string_token() {
            codepoint_stream string_value;
            uint32_t string_match_cp = lookahead(0);
            advance();
            css_token_ptr result = std::make_shared<css_token>(css_token::id::string, m_la[0].row, m_la[0].col);

            while(true) {
                if(lookahead(0) == string_match_cp) {
                    advance();
                    result->set_string_value(string_value);
                    return result;
                } else if(lookahead(0) == eof_indicator) {
                    spdlog::warn("consume_string_token error during tokenisation, string was ill-formed, eof during string.");
                    result->set_string_value(string_value);
                    return result;
                } else if(is_newline(lookahead(0))) {
                    spdlog::warn("consume_string_token error during tokenisation, newline in string.");
                    // ... and return bad string token.
                    result->m_id = css_token::id::bad_string;
                    result->set_string_value(string_value);
                    return result;
                } else if(lookahead(0) == '\\') {
                    // consume reverse solidus
                    advance();
                    if(lookahead(0) == eof_indicator) {
                        // do nothing.
                    } else if(is_newline(lookahead(0))) {
                        // consume the newline
                        advance();
                    } else {
                        // consuming an escaped code point.
                        string_value.emplace_back(consume_escaped_cp());
                    }
                } else {
                    string_value.emplace_back(lookahead(0));
                    advance();
                }
            }
        }

        css_token_list tokenize() {
            while(lookahead(0) != eof_indicator) {
                if(lookahead(0) == eof_indicator) {
                    // End of input stream so finish parsing.
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::token_eof, m_la[0].row, m_la[0].col));
                } else if(lookahead(0) == '/' && lookahead(1) == '*') {
                    advance(2);
                    consume_comment();
                } else if(lookahead(0) == '/' && lookahead(1) == '/') {
                    advance(2);
                    while(!is_newline(lookahead(0)) && lookahead(0) != eof_indicator) {
                        advance();
                    }
                } else if(is_whitespace(lookahead(0))) {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::whitespace, m_la[0].row, m_la[0].col));
                    consume_whitepace();
                } else if(lookahead(0) == '"' || lookahead(0) == '\'') {
                    m_tokens.emplace_back(consume_string_token());
                } else if(lookahead(0) == '#') {
                    advance();
                    // XXX
                    if(is_ident_codepoint(lookahead(0)) || is_valid_escape(lookahead(0), lookahead(1))) {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::hash, m_la[0].row, m_la[0].col));
                        if(is_ident_sequence(lookahead(0), lookahead(1), lookahead(2))) {
                            m_tokens.back()->m_hash_type = css_token::hash_type::id;
                        }
                        m_tokens.back()->set_string_value(consume_ident_sequence());
                    } else {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ '#' });
                    }
                } else if(lookahead(0) == '(') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::lparens, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == ')') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::rparens, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == '{') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::lbrace, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == '}') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::rbrace, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == '[') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::lbracket, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == ']') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::rbracket, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == ';') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::semicolon, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == ':') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::colon, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == ',') {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::comma, m_la[0].row, m_la[0].col));
                    advance();
                } else if(lookahead(0) == '+') {
                    if(is_digit(lookahead(1))) {
                        m_tokens.emplace_back(consume_numeric_token());
                    } else {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ lookahead(0) });
                        advance();
                    }
                } else if(lookahead(0) == '-') {
                    if(is_digit(lookahead(1))) {
                        m_tokens.emplace_back(consume_numeric_token());
                    } else if(lookahead(1) == '-' && lookahead(2) == '>') {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::cdc, m_la[0].row, m_la[0].col));
                        advance(3);
                    } else if(is_ident_sequence(lookahead(1), lookahead(2), lookahead(3))) {
                        m_tokens.emplace_back(consume_identlike_token());
                    } else {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ lookahead(0) });
                        advance();
                    }
                } else if(lookahead(0) == '.') {
                    if(is_digit(lookahead(1))) {
                        m_tokens.emplace_back(consume_numeric_token());
                    } else {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ lookahead(0) });
                        advance();
                    }
                } else if(lookahead(0) == '<') {
                    if(lookahead(1) == '!' && lookahead(2) == '-' && lookahead(3) == '-') {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::cdo, m_la[0].row, m_la[0].col));
                        advance(4);
                    } else {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ lookahead(0) });
                        advance();
                    }
                } else if(lookahead(0) == '@') {
                    if(is_ident_sequence(lookahead(1), lookahead(2), lookahead(3))) {
                        advance();
                        css_token token{ css_token::id::at, m_la[0].row, m_la[0].col };
                        token.set_string_value(consume_ident_sequence());
                        m_tokens.emplace_back(std::make_shared<css_token>(token));
                    } else {
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ lookahead(0) });
                        advance();
                    }
                } else if(lookahead(0) == '\\') {
                    if(is_valid_escape(lookahead(0), lookahead(1))) {
                        m_tokens.emplace_back(consume_identlike_token());
                    } else {
                        spdlog::warn("lexer::lexer parse error, encountered invalid escape sequence.");
                        m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                        m_tokens.back()->set_string_value({ lookahead(0) });
                        advance();
                    }
                } else if(lookahead(0) == 'u' || lookahead(0) == 'U') {
                    // going to disallow unicode range token.
                    m_tokens.emplace_back(consume_identlike_token());
                } else if(is_digit(lookahead(0))) {
                    m_tokens.emplace_back(consume_numeric_token());
                } else if(is_ident_start_codepoint(lookahead(0))) {
                    m_tokens.emplace_back(consume_identlike_token());
                } else {
                    m_tokens.emplace_back(std::make_shared<css_token>(css_token::id::delimiter, m_la[0].row, m_la[0].col));
                    m_tokens.back()->set_string_value({ lookahead(0) });
                    advance();
                }
            }
            return m_tokens;
        }

    private:
        using cp_const_iterator = std::vector<augmented_codepoint>::const_iterator;
        using lookahead_buffer = std::array<augmented_codepoint, 4>;

        std::vector<augmented_codepoint> m_input;
        cp_const_iterator m_it;
        cp_const_iterator m_end;
        lookahead_buffer m_la;
        css_token_list m_tokens;
    };

    // https://drafts.csswg.org/css-syntax/#tokenizer-algorithms
    css_token_list css_tokenizer(std::string_view utf8)
    {
        auto input_stream = utf8_to_cp(utf8);

        if(input_stream.empty()) {
            spdlog::error("css_tokenizer: No code points to parse.");
            return{ };
        }

        tokenizer_helper helper(input_stream);
        return helper.tokenize();
    }
}

TEST(css_tokenizer, fragments)
{
    using namespace css;
    auto tok_list = css_tokenizer("");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer(" /* ");
    EXPECT_EQ(tok_list.size(), 1);
    tok_list = css_tokenizer("/*");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer("body /*");
    EXPECT_EQ(*tok_list[0], css_token::id::ident);
    EXPECT_EQ(*tok_list[1], css_token::id::whitespace);
    EXPECT_EQ(tok_list.size(), 2);
    tok_list = css_tokenizer("//");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer("//\n");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer("//\r");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer("//\f");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer("// \n");
    EXPECT_EQ(tok_list.size(), 0);
    tok_list = css_tokenizer("\"\"");
    EXPECT_EQ(tok_list.size(), 1);
    EXPECT_EQ(*tok_list[0], css_token::id::string);
    tok_list = css_tokenizer("\"abcde\"");
    EXPECT_EQ(tok_list.size(), 1);
    EXPECT_EQ(*tok_list[0], css_token::id::string);
}

TEST(css_tokenizer, cdc_cdo_test)
{
    using namespace css;
    auto tok_list = css_tokenizer("<!-- some test -->");
    EXPECT_EQ(tok_list.size(), 7);
    EXPECT_EQ(tok_list[0]->token_id(), css_token::id::cdo);
    EXPECT_EQ(tok_list[1]->token_id(), css_token::id::whitespace);
    EXPECT_EQ(tok_list[2]->token_id(), css_token::id::ident);
    EXPECT_EQ(tok_list[3]->token_id(), css_token::id::whitespace);
    EXPECT_EQ(tok_list[4]->token_id(), css_token::id::ident);
    EXPECT_EQ(tok_list[5]->token_id(), css_token::id::whitespace);
    EXPECT_EQ(tok_list[6]->token_id(), css_token::id::cdc);
}

TEST(css_tokenizer, cdc_complex_test)
{
    using namespace css;
    auto tokens = css_tokenizer("body {\n"
        "font-family: 'Times New Roman', serif;\n"
        "background: linear-gradient(135deg, #2c1810 0%, #1a0f08 100%);\n"
        "color: #e6d4b7;\n"
        "padding: 20px;\n"
        "min-height: 100vh;\n}");
    EXPECT_EQ(tokens.size(), 50);
    std::vector<css_token::id> tok_id_list{ css_token::id::ident, css_token::id::whitespace, css_token::id::lbrace, css_token::id::whitespace, 
        css_token::id::ident, css_token::id::colon, css_token::id::whitespace, css_token::id::string, css_token::id::comma, css_token::id::whitespace, css_token::id::ident, css_token::id::semicolon, css_token::id::whitespace, 
        css_token::id::ident, css_token::id::colon, css_token::id::whitespace, css_token::id::function, css_token::id::dimension, css_token::id::comma, css_token::id::whitespace, 
            css_token::id::hash, css_token::id::whitespace, css_token::id::percentage, css_token::id::comma, css_token::id::whitespace, css_token::id::hash, css_token::id::whitespace, css_token::id::percentage, 
            css_token::id::rparens, css_token::id::semicolon, css_token::id::whitespace, 
        css_token::id::ident, css_token::id::colon, css_token::id::whitespace, css_token::id::hash, css_token::id::semicolon, css_token::id::whitespace, 
        css_token::id::ident, css_token::id::colon, css_token::id::whitespace, css_token::id::dimension, css_token::id::semicolon, css_token::id::whitespace, 
        css_token::id::ident, css_token::id::colon, css_token::id::whitespace, css_token::id::dimension, css_token::id::semicolon, css_token::id::whitespace, css_token::id::rbrace
     };
     EXPECT_EQ(tokens.size(), tok_id_list.size());
     for(size_t n = 0; n != tokens.size(); ++n) {
        EXPECT_EQ(tokens[n]->token_id(), tok_id_list[n]);
     }
}

TEST(css_tokenizer, selector_test)
{
    using namespace css;
    auto tokens = css_tokenizer("body>div:hover{color\n");
    EXPECT_EQ(tokens.size(), 7);
}

TEST(css_tokenizer, at_rules_test)
{
    using namespace css;
    auto tokens = css_tokenizer("@namespace toto \"http://toto.example.org\";\n");
    EXPECT_EQ(tokens.size(), 6);

    tokens = css_tokenizer("@namespace \"http://example.com/foo\";\n");
    EXPECT_EQ(tokens.size(), 4);
    
    tokens = css_tokenizer("@namespace \"http://example.com/foo\";\n");
    EXPECT_EQ(tokens.size(), 4);
}

TEST(css_tokenizer, i18_test)
{
    using namespace css;
    std::string test_string{ "你好世界" };
    auto tokens = css_tokenizer(test_string);
    EXPECT_EQ(tokens.size(), 1);
    EXPECT_EQ(tokens[0]->token_id(), css_token::id::ident);
    EXPECT_EQ(tokens[0]->get_string_utf8(), test_string);

    std::string test_string2{ "\"你好世界\"" };
    tokens = css_tokenizer(test_string2);
    EXPECT_EQ(tokens.size(), 1);
    EXPECT_EQ(tokens[0]->token_id(), css_token::id::string);
    // n.b. we are comparing against test_string in the line below as we
    // expect the quotation marks to be removed by the tokenization code.
    EXPECT_EQ(tokens[0]->get_string_utf8(), test_string);
}

TEST(css_tokenizer, hex_digit_test)
{
    using namespace css;
    uint32_t n = 0;
    for(uint32_t cp = '0'; cp != '9'; ++cp) {
        EXPECT_EQ(decode_hexdigit(cp), n++);
    }
    for(uint32_t cp = 'a', n = 10; cp != 'f'; ++cp) {
        EXPECT_EQ(decode_hexdigit(cp), n++);
    }
    for(uint32_t cp = 'A', n = 10; cp != 'F'; ++cp) {
        EXPECT_EQ(decode_hexdigit(cp), n++);
    }
    for(uint32_t cp = 'g'; cp != 'z'; ++cp) {
        EXPECT_THROW(decode_hexdigit(cp), std::runtime_error);
    
    }
    EXPECT_THROW(decode_hexdigit(0), std::runtime_error);
    EXPECT_THROW(decode_hexdigit(max_codepoint), std::runtime_error);
}

TEST(css_tokenizer, url_parse_test)
{
    using namespace css;
    auto test_string = "h1 { background: url(chess.png) }";
    auto tokens = css_tokenizer(test_string);
    EXPECT_EQ(tokens.size(), 10);
    EXPECT_EQ(tokens[7]->token_id(), css_token::id::url);
}