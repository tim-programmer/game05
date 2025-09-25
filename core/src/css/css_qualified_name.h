#pragma once

#include <string>
#include <string_view>

namespace css {

   class qualified_name {
    public:
        qualified_name() = default;
        explicit qualified_name(std::string_view qn) : m_qualified_name(qn) {}
        explicit qualified_name(std::string_view ns, std::string_view qn) : m_namespace(ns), m_qualified_name(qn) {}
        std::string to_string() const { return m_namespace + (m_namespace.empty() ? "" : "!") + m_qualified_name; }
        bool has_namespace() const noexcept { return m_has_namespace; }
        const std::string& ns() const { return m_namespace; }
        const std::string& qn() const { return m_qualified_name; }
        void set_ns(std::string_view ns) { m_namespace = ns; }
        void set_qn(std::string_view qn) { m_qualified_name = qn; }
    private:
        bool m_has_namespace{ false };
        std::string m_namespace;
        std::string m_qualified_name;
    };

}
