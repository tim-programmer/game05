#pragma once

#include <cstdint>
#include <format>
#include <memory>
#include <vector>

#include "core_util.h"
#include "utf8_decode.h"

namespace css {

    using codepoint_stream = std::vector<uint32_t>;

    struct css_token
    {
        using numeric_type = double;
        enum class id {
            none,
            at,
            bad_string,
            bad_url,
            cdc,
            cdo,
            colon,
            comma,
            delimiter,
            dimension,
            function,
            hash,
            ident,
            lbrace,
            lbracket,
            lparens,
            number,
            percentage,
            rbrace,
            rbracket,
            rparens,
            semicolon,
            string,
            url,
            whitespace,
            token_eof,
        };

        enum class hash_type { id, unrestricted };

        css_token() = default;
        css_token(id tok_id, int row, int col) : m_id(tok_id), m_loc(row, col) {}
        bool operator==(css_token::id id) const noexcept { return m_id == id; }
        bool operator!=(css_token::id id) const noexcept { return !operator==(id); }
        bool operator==(css_token::hash_type value) const noexcept { return m_hash_type == value; }
        bool operator!=(css_token::hash_type value) const noexcept { return !operator==(value); }
        // Set location in the source that the token came from.
        void set_loc(int row, int col) noexcept { m_loc.first = row; m_loc.second = col; }
        const codepoint_stream& get_codepoints() const noexcept { return m_string_value; }
        const std::string& get_string_utf8() const noexcept { return m_string_utf8; }
        int row() const noexcept { return m_loc.first; }
        int column() const noexcept { return m_loc.second; }
        core::code_location location() const { return m_loc; }
        css_token::id token_id() const noexcept { return m_id; }
        constexpr bool is(css_token::id id) const noexcept { return m_id == id; }
        numeric_type numeric_value() const noexcept { return m_nvalue; }
        void set_string_value(const codepoint_stream& codepoints) {
            m_string_value = codepoints;
            m_string_utf8 = cp_to_utf8(m_string_value);
        }
        std::string to_string()
        {
            switch(m_id) {
                case css_token::id::none:           return "<<none>>";
                case css_token::id::at:             [[fallthrough]];
                case css_token::id::function:       [[fallthrough]];
                case css_token::id::ident:          [[fallthrough]];
                case css_token::id::delimiter:      [[fallthrough]];
                case css_token::id::bad_string:     [[fallthrough]];
                case css_token::id::bad_url:        [[fallthrough]];
                case css_token::id::string:         [[fallthrough]];
                case css_token::id::url:            return get_string_utf8();
                case css_token::id::dimension:      return std::format("{}{}", m_nvalue, get_string_utf8());
                case css_token::id::number:         return std::format("{}", m_nvalue);
                case css_token::id::percentage:     return std::format("{}%", m_nvalue);
                case css_token::id::hash:           return std::format("#{}", get_string_utf8());
                case css_token::id::cdc:            return "CDC";
                case css_token::id::cdo:            return "CDO";
                case css_token::id::colon:          return ":";
                case css_token::id::comma:          return ",";
                case css_token::id::lbrace:         return "{{";
                case css_token::id::lbracket:       return "[";
                case css_token::id::lparens:        return "(";
                case css_token::id::rbrace:         return "}}";
                case css_token::id::rbracket:       return "]";
                case css_token::id::rparens:        return ")";
                case css_token::id::semicolon:      return ";";
                case css_token::id::whitespace:     return " ";
                case css_token::id::token_eof:      return "<<EOF>>";
                default: return "<<unknown>>";
            }
        }
        /// @brief  Checks to see if the token is an identifier token and matches the given string. If there is no
        ///  string given then it just checks if this is an identifier token.
        /// @param[in] s Optional string to match as an identifier.
        /// @return false if this token is not an identifier or does not match the optional string.
        /// @return true if this token is an identifier and matches the optional string if given.
        bool is_ident(std::string_view s = {}) { return m_id == id::ident ? (s.empty() ? true : s == m_string_utf8) : false; }
        friend class tokenizer_helper;
    protected:
        void set_numeric_value(numeric_type value) { m_nvalue = value; }
        void set_token_id(css_token::id new_id) { m_id = new_id; }
    private:
        numeric_type m_nvalue{ 0 };
        css_token::id m_id{ id::none };
        // n.b. the string value is a string of full code-points.
        codepoint_stream m_string_value;
        // String value encoded in utf-8
        std::string m_string_utf8;
        // Starting row and column in the source css that the token was from. 
        core::code_location m_loc;
        hash_type m_hash_type{ hash_type::unrestricted };
    };

    using css_token_ptr = std::shared_ptr<css_token>;
    using css_token_list = std::vector<css_token_ptr>;
}

template <> struct std::formatter<css::css_token> {
    char presentation = 'f';
    constexpr auto parse(std::format_parse_context& ctx) -> decltype(ctx.begin()) {
        auto it = ctx.begin(), end = ctx.end();
        if (it != end && (*it == 'f' || *it == 's' || *it == 'r')) {
            presentation = *it++;
        }
        if (it != end && *it != '}') {
            throw std::format_error("invalid format");
        }
        return it;
    }

    // Formatting implementation
    auto format(const css::css_token& token, std::format_context& ctx) const -> decltype(ctx.out()) {
        using namespace css;
        std::string id_str;
        static const char* const id_table[] = {
            "not-a-token",
            "at",
            "bad_string",
            "bad_url",
            "cdc",
            "cdo",
            "colon",
            "comma",
            "delimiter",
            "dimension",
            "function",
            "hash",
            "ident",
            "lbrace",
            "lbracket",
            "lparens",
            "number",
            "percentage",
            "rbrace",
            "rbracket",
            "rparens",
            "semicolon",
            "string",
            "url",
            "whitespace",
            "eof",
        };
        if(presentation == 'f') {
            switch(token.token_id()) {
                case css_token::id::none:          return format_to(ctx.out(), "not-a-token");
                case css_token::id::at:            return format_to(ctx.out(), "token: at(@) '{}'", token.get_string_utf8());
                case css_token::id::bad_string:    return format_to(ctx.out(), "token: bad string '{}'", token.get_string_utf8());
                case css_token::id::bad_url:       return format_to(ctx.out(), "token: bad url '{}'", token.get_string_utf8());
                case css_token::id::cdc:           return format_to(ctx.out(), "token: CDC");
                case css_token::id::cdo:           return format_to(ctx.out(), "token: CDO");
                case css_token::id::colon:         return format_to(ctx.out(), "token: :");
                case css_token::id::comma:         return format_to(ctx.out(), "token: ,");
                case css_token::id::delimiter:     return format_to(ctx.out(), "token: delimiter {}", token.get_string_utf8());
                case css_token::id::dimension:     return format_to(ctx.out(), "token: dimension {}{}", token.numeric_value(), token.get_string_utf8());
                case css_token::id::function:      return format_to(ctx.out(), "token: function '{}'", token.get_string_utf8());
                case css_token::id::hash:          return format_to(ctx.out(), "token: hash '{}' {}", token.get_string_utf8(), token == css_token::hash_type::id ? "id" : "unrestricted");
                case css_token::id::ident:         return format_to(ctx.out(), "token: ident '{}'", token.get_string_utf8());
                case css_token::id::lbrace:        return format_to(ctx.out(), "token: {{");
                case css_token::id::lbracket:      return format_to(ctx.out(), "token: [");
                case css_token::id::lparens:       return format_to(ctx.out(), "token: (");
                case css_token::id::number:        return format_to(ctx.out(), "token: {}", token.numeric_value());
                case css_token::id::percentage:    return format_to(ctx.out(), "token: {}%", token.numeric_value());
                case css_token::id::rbrace:        return format_to(ctx.out(), "token: }}");
                case css_token::id::rbracket:      return format_to(ctx.out(), "token: ]");
                case css_token::id::rparens:       return format_to(ctx.out(), "token: )");
                case css_token::id::semicolon:     return format_to(ctx.out(), "token: ;");
                case css_token::id::string:        return format_to(ctx.out(), "token: string '{}'", token.get_string_utf8());
                case css_token::id::url:           return format_to(ctx.out(), "token: url '{}'", token.get_string_utf8());
                case css_token::id::whitespace:    return format_to(ctx.out(), "token: whitespace");
                case css_token::id::token_eof:     return format_to(ctx.out(), "token: EOF");
                default: return format_to(ctx.out(), "unknown");
            }
        } else if(presentation == 's' || presentation == 'r') {
            std::string row_column;
            if(presentation == 'r') {
                row_column = std::format("line:{}; col:{}; ", token.row(), token.column());
            }
            std::string value = token.get_string_utf8();
            if(token == css_token::id::dimension) {
                value = std::format("{}{}", token.numeric_value(), value);
            } else if(token == css_token::id::number) {
                value = std::format("{}", token.numeric_value());
            } else if(token == css_token::id::percentage) {
                value = std::format("{}%", token.numeric_value());
            }
            return format_to(ctx.out(), "{}{} {}", row_column, id_table[static_cast<size_t>(token.token_id())], value);
        } else {
            return format_to(ctx.out(), "invalid format");
        }
    }
};
