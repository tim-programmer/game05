#pragma once

#include <exception>
#include <memory>
#include <source_location>

#include "css_lexer.h"

namespace css {

    struct parse_error : public std::runtime_error {
        explicit  parse_error(std::string_view message, css_token token = {}, std::source_location location = std::source_location::current()) 
            : std::runtime_error(std::string(message)) 
            , m_location(location)
            , m_token(token)
        {
        }
        template<typename... Args>
        explicit parse_error(fmt::format_string<Args...> fmt, css_token token = {}, std::source_location location = std::source_location::current(), Args&&... args) 
            : std::runtime_error(fmt::format(fmt, std::forward<Args>(args)...))
            , m_location(location)
            , m_token(token)
        {
        }
        const char* what() const noexcept override {
            static thread_local std::string message;
            // XXX better if we use just use the token formatting already in place.
            if(m_token.m_id != css_token::id::none) {
                message = fmt::format("{} thrown in source '{}',{}", std::runtime_error::what(), m_location.file_name(), m_location.line());
            } else {
                message = fmt::format("RC({}, {}) : {} thrown in source '{}',{}", m_token.row(), m_token.column(), std::runtime_error::what(), m_location.file_name(), m_location.line());
            }
            return message.c_str();
        }
        const std::source_location& source_location() const noexcept { return m_location; }
    private:
        std::source_location m_location;
        css_token m_token;
    };

    class stylesheet {
    public:
    private:
    };

    std::optional<stylesheet> parse_stylesheeet(std::string_view utf8);
}