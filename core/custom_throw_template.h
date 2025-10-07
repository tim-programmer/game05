#include <exception>
#include <format>
#include <memory>
#include <source_location>

struct parse_error : public std::runtime_error {
    
    explicit  parse_error(std::string_view message) 
        : std::runtime_error(std::string(message)) 
        , m_location(std::source_location::current())
    {
    }

    template<typename... Args>
    explicit parse_error(std::format_string<Args...> fmt, Args&&... args)
        : std::runtime_error(std::format(fmt, std::forward<Args>(args)...))
        , m_location(std::source_location::current())
    {
    }

    const char* what() const noexcept override {
        static thread_local std::string message;
        message = fmt::format("RC({}, {}) : {} thrown in source '{}',{}", m_token.row(), m_token.column(), std::runtime_error::what(), m_location.file_name(), m_location.line());
        return message.c_str();
    }

    const std::source_location& source_location() const noexcept { return m_location; }
    
private:
    std::source_location m_location;
};
