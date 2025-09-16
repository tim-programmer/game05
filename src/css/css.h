#pragma once

#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace css {

    struct dimension {
        double value;
        std::string unit;
    };

    struct color {
        uint8_t r, g, b, a;
    };

    using variant = std::variant<
        std::string,
        double,
        dimension,
        color,
        std::vector<std::shared_ptr<variant>> 
    >;

    class value {
    public:
        explicit value(variant v) : m_value(std::move(v)) {}
        template<typename T> std::optional<T> get() const { 
            if(m_value.holds_alternate<T>()) {
                return std::get<T>(m_value);
            }
            return std::nullopt;
        }
        const variant& get() const { return m_value; }
        std::string to_string() const {
            return std::visit([] (const auto& v) -> std::string {
                using T = std::decay_t<decltype(v)>;
                if constexpr(std::is_same_v<T, std::string>) {
                    return v;
                } else if constexpr(std::is_same_v<T, double>) {
                    return std::format("{}", v);
                } else if constexpr(std::is_same_v<T, color>) {
                    // XXX
                    //return std::format("rgba({},{},{},{})", );
                }
                return "unknown";
            }, m_value);
        }
    private:
        variant m_value;
    };

    using value_ptr = std::shared_ptr<value>;

    class declaration {
    public:
        explicit declaration(const std::string& property, value_ptr v, bool important = false)
            : m_property(property)
            , m_value(v)
            , m_important(important)
        {}
    private:
        std::string m_property;
        value_ptr m_value;
        bool m_important;
    };

    using declaration_ptr = std::unique_ptr<declaration>;

    class rule {
    public:
        enum class type {
            style,
            media,
            import,
            fontface,
            keyframe,
        };
    private:
    };

    using rule_ptr = std::unique_ptr<rule>;
}
