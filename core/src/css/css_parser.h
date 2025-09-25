#pragma once

#include <exception>
#include <memory>
#include <source_location>

#include "css.h"
#include "css_tokenizer.h"

namespace css {

    struct parse_error : public std::runtime_error {
        explicit  parse_error(std::string_view message, css_token token = {}) 
            : std::runtime_error(std::string(message)) 
            , m_location(std::source_location::current())
            , m_token(token)
        {
        }
        template<typename... Args>
        explicit parse_error(fmt::format_string<Args...> fmt, css_token token, Args&&... args)
            : std::runtime_error(fmt::format(fmt, std::forward<Args>(args)...))
            , m_location(std::source_location::current())
            , m_token(token)
        {
        }
        explicit  parse_error(std::string_view message, css_token_ptr tokenp) 
            : std::runtime_error(std::string(message)) 
            , m_location(std::source_location::current())
            , m_token(*tokenp)
        {
        }
        template<typename... Args>
        explicit parse_error(fmt::format_string<Args...> fmt, Args&&... args)
            : std::runtime_error(fmt::format(fmt, std::forward<Args>(args)...))
            , m_location(std::source_location::current())
        {
        }
        template<typename... Args>
        explicit parse_error(fmt::format_string<Args...> fmt, css_token_ptr tokenp, Args&&... args) 
            : std::runtime_error(fmt::format(fmt, std::forward<Args>(args)...))
            , m_location(std::source_location::current())
            , m_token(*tokenp)
        {
        }
        const char* what() const noexcept override {
            static thread_local std::string message;
            // XXX better if we use just use the token formatting already in place.
            if(m_token != css_token::id::none) {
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

    std::optional<stylesheet> parse_stylesheet(std::string_view title, std::string_view utf8);
}