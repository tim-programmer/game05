#pragma once

#include <mutex>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

struct changed_file
{
    explicit changed_file(const std::string& name, unsigned flags) : m_name(name), m_flags(flags) {}
    enum mask : unsigned {
        file_created = 1u << 0,
        file_modified = 1u << 1,
        file_deleted = 1u << 2,
    };
    /// @brief Name of the file that was changed.
    std::string m_name;
    /// @brief Flag bits from mask.
    unsigned m_flags{ 0 };
};

class file_notifier
{
public:
    file_notifier();
    ~file_notifier();
    void watch(std::string_view path, bool recursive = true);
    /// Function run as a thread.
    void operator()(std::stop_token stoken);
    std::vector<changed_file> files_changed();
private:
    std::mutex m_mtx{ };
    std::vector<std::string> m_watched_paths{ };
    // Delete copy and move since we don't want our threaded code being tossed around.
    file_notifier(const file_notifier&) = delete;
    file_notifier& operator=(const file_notifier&) = delete;
    file_notifier(file_notifier&&) = delete;
    file_notifier& operator=(file_notifier&&) = delete;

    std::vector<changed_file> m_files_changed;
    std::jthread m_thread;
};
