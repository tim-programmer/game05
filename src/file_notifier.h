#pragma once

#include <mutex>
#include <string>
#include <string_view>
#include <stop_token>

class file_notifier
{
public:
    file_notifier();
    ~file_notifier();
    void watch(std::string_view path, bool recursive = true);
    /// Function run as a thread.
    void operator()(std::stop_token stoken);
private:
    std::mutex mtx_{ };
    std::vector<std::string> watched_paths_{ };
    // Delete copy and move since we don't want our threaded code being tossed around.
    file_notifier(const file_notifier&) = delete;
    file_notifier& operator=(const file_notifier&) = delete;
    file_notifier(file_notifier&&) = delete;
    file_notifier& operator=(file_notifier&&) = delete;
};
