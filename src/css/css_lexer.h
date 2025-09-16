#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <spdlog/spdlog.h>

#include "utf8_decode.h"

namespace css {

    using codepoint_stream = std::vector<uint32_t>;

    enum class numeric_type {
        integer,
        number,
    };

    union numeric_value {
        double m_double_value;
        int64_t m_integer_value;
    };

    struct css_token
    {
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

        enum class hash_type {
            id,
            unrestricted,
        };

        void set_string_value(const codepoint_stream& codepoints) {
            m_string_value = codepoints;
            m_string_utf8 = cp_to_utf8(m_string_value);
        }
        // Set location in the source that the token came from.
        void set_loc(int row, int col) noexcept { m_row = row; m_column = col; }
        const codepoint_stream& get_codepoints() const noexcept { return m_string_value; }
        const std::string& get_string_utf8() const noexcept { return m_string_utf8; }
        int row() const noexcept { return m_row; }
        int column() const noexcept { return m_column; }
        std::string to_string();

        css_token() = default;
        css_token(id tok_id, int row, int col) : m_id(tok_id), m_row(row), m_column(col) {}
        css_token::id m_id{ id::none };
        hash_type m_hash_type{ hash_type::unrestricted };
        numeric_type m_ntype{ numeric_type::integer };
        numeric_value m_nvalue{ 0 };
    private:
        // n.b. the string value is a string of full code-points.
        codepoint_stream m_string_value;
        // String value encoded in utf-8
        std::string m_string_utf8;
        // Row in the sourcee css that the token was from.
        int m_row{ 0 };
        // Starting column in the source css that the token was from. 
        int m_column{ 0 };
    };

    using css_token_ptr = std::shared_ptr<css_token>;
    using css_token_list = std::vector<css_token_ptr>;

    css_token_list css_lexer(std::string_view utf8);
}

template <> struct fmt::formatter<css::css_token> {
    char presentation = 'f';
    // constexpr auto parse(fmt::format_parse_context&) -> const char* {
    //     return 0;
    // }
    constexpr auto parse(format_parse_context& ctx) -> decltype(ctx.begin()) {
        auto it = ctx.begin(), end = ctx.end();
        if (it != end && (*it == 'f' || *it == 's' || *it == 'r')) {
            presentation = *it++;
        }
        if (it != end && *it != '}') {
            throw format_error("invalid format");
        }
        return it;
    }

    // Formatting implementation
    auto format(const css::css_token& token, format_context& ctx) const -> decltype(ctx.out()) {
        using namespace css;
        std::string id_str;
        const char* const id_table[] = {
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
            switch(token.m_id) {
                case css_token::id::none:          return format_to(ctx.out(), "not-a-token");
                case css_token::id::at:            return format_to(ctx.out(), "token: at(@) '{}'", token.get_string_utf8());
                case css_token::id::bad_string:    return format_to(ctx.out(), "token: bad string '{}'", token.get_string_utf8());
                case css_token::id::bad_url:       return format_to(ctx.out(), "token: bad url '{}'", token.get_string_utf8());
                case css_token::id::cdc:           return format_to(ctx.out(), "token: CDC");
                case css_token::id::cdo:           return format_to(ctx.out(), "token: CDO");
                case css_token::id::colon:         return format_to(ctx.out(), "token: :");
                case css_token::id::comma:         return format_to(ctx.out(), "token: ,");
                case css_token::id::delimiter:     return format_to(ctx.out(), "token: delimiter {}", token.get_string_utf8());
                case css_token::id::dimension:     return format_to(ctx.out(), "token: dimension {}{}", token.m_ntype == numeric_type::integer ? token.m_nvalue.m_integer_value : token.m_nvalue.m_double_value, token.get_string_utf8());
                case css_token::id::function:      return format_to(ctx.out(), "token: function '{}'", token.get_string_utf8());
                case css_token::id::hash:          return format_to(ctx.out(), "token: hash '{}' {}", token.get_string_utf8(), token.m_hash_type == css_token::hash_type::id ? "id" : "unrestricted");
                case css_token::id::ident:         return format_to(ctx.out(), "token: ident '{}'", token.get_string_utf8());
                case css_token::id::lbrace:        return format_to(ctx.out(), "token: {{");
                case css_token::id::lbracket:      return format_to(ctx.out(), "token: [");
                case css_token::id::lparens:       return format_to(ctx.out(), "token: (");
                case css_token::id::number:        return format_to(ctx.out(), "token: {}", token.m_ntype == numeric_type::integer ? token.m_nvalue.m_integer_value : token.m_nvalue.m_double_value);
                case css_token::id::percentage:    return format_to(ctx.out(), "token: {}%", token.m_ntype == numeric_type::integer ? token.m_nvalue.m_integer_value : token.m_nvalue.m_double_value);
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
                row_column = fmt::format("line:{}; col:{}; ", token.row(), token.column());
            }
            std::string value = token.get_string_utf8();
            if(token.m_id == css_token::id::dimension) {
                value = fmt::format("{}{}", token.m_ntype == numeric_type::integer ? token.m_nvalue.m_integer_value : token.m_nvalue.m_double_value, value);
            } else if(token.m_id == css_token::id::number) {
                value = fmt::format("{}", token.m_ntype == numeric_type::integer ? token.m_nvalue.m_integer_value : token.m_nvalue.m_double_value);
            } else if(token.m_id == css_token::id::percentage) {
                value = fmt::format("{}%", token.m_ntype == numeric_type::integer ? token.m_nvalue.m_integer_value : token.m_nvalue.m_double_value);
            }
            return format_to(ctx.out(), "{}{} {}", row_column, id_table[static_cast<size_t>(token.m_id)], value);
        } else {
            return format_to(ctx.out(), "invalid format");
        }
    }
};

