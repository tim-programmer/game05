#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <spdlog/spdlog.h>

#ifdef __linux__
#include <sys/inotify.h>
#include <sys/select.h>
#include <unistd.h>
#endif

#include "core_util.h"
#include "file_notifier.h"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

#ifdef __linux__
struct ScopedFd {
    int fd{ -1 };
    ~ScopedFd()
    {
        if (fd >= 0)
            close(fd);
    }
};

constexpr uint32_t kWatchMask = IN_MODIFY | IN_CREATE | IN_DELETE;
#endif

}

void file_notifier::watch(std::string_view path, bool recursive)
{
    std::vector<std::string> watched_paths;
    watched_paths.emplace_back(path);
    if (recursive) {
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(path, ec);
            !ec && it != fs::recursive_directory_iterator();
            it.increment(ec)) {
            if (it->is_directory(ec))
                watched_paths.emplace_back(it->path().string());
        }
    }

    std::lock_guard<std::mutex> lck(m_mtx);
    m_watched_paths.insert(m_watched_paths.end(),
        std::make_move_iterator(watched_paths.begin()),
        std::make_move_iterator(watched_paths.end()));
}

file_notifier::file_notifier()
{
    m_thread = std::jthread([this](std::stop_token stoken) {
        (*this)(stoken);
    });
}

file_notifier::~file_notifier()
{
    if (m_thread.joinable()) {
        m_thread.request_stop();
        m_thread.join();
    }
}

void file_notifier::operator()(std::stop_token stoken)
{
    try {
#ifdef __linux__
        ScopedFd inotify{ inotify_init() };
        if (inotify.fd == -1) {
            spdlog::error("inotify_init failed: {}", std::strerror(errno));
            return;
        }
        const int inotify_fd = inotify.fd;
        fd_set read_set;
#endif

        std::map<int, std::string> watched_file_map;

        while (!stoken.stop_requested()) {
#ifdef __linux__
            FD_ZERO(&read_set);
            FD_SET(inotify_fd, &read_set);
            timeval tv{ 0, 100000 };
            const int ready = select(inotify_fd + 1, &read_set, nullptr, nullptr, &tv);
            if (ready > 0) {
                alignas(inotify_event) char read_buffer[4096];
                const ssize_t nbytes = read(inotify_fd, read_buffer, sizeof(read_buffer));
                if (nbytes < 0) {
                    if (errno != EINTR && errno != EAGAIN)
                        spdlog::error("error on read from inotify: {} ({})", std::strerror(errno), errno);
                } else {
                    ssize_t offset = 0;
                    while (offset + static_cast<ssize_t>(sizeof(inotify_event)) <= nbytes) {
                        const auto* event = reinterpret_cast<const inotify_event*>(read_buffer + offset);
                        const ssize_t event_size = static_cast<ssize_t>(sizeof(inotify_event) + event->len);
                        if (offset + event_size > nbytes)
                            break;
                        offset += event_size;

                        auto it = watched_file_map.find(event->wd);
                        if (it == watched_file_map.end())
                            continue;

                        if (event->mask & IN_IGNORED) {
                            const std::string path = it->second;
                            spdlog::warn("removing path '{}' from watch list.", path);
                            watched_file_map.erase(it);
                            const int fd = inotify_add_watch(inotify_fd, path.c_str(), kWatchMask);
                            if (fd >= 0)
                                watched_file_map[fd] = path;
                            continue;
                        }

                        std::string filename;
                        if (event->len > 0) {
                            const char* end = static_cast<const char*>(std::memchr(event->name, '\0', event->len));
                            filename.assign(event->name, end ? static_cast<size_t>(end - event->name) : event->len);
                        }

                        unsigned mask = 0;
                        if (event->mask & IN_CREATE)
                            mask |= changed_file::mask::file_created;
                        if (event->mask & IN_DELETE)
                            mask |= changed_file::mask::file_deleted;
                        if (event->mask & IN_MODIFY)
                            mask |= changed_file::mask::file_modified;

                        spdlog::info("File changed: {}/{}", it->second, filename);
                        std::lock_guard<std::mutex> lck(m_mtx);
                        m_files_changed.emplace_back(filename, mask);
                    }
                }
            }
#else
            std::this_thread::sleep_for(100ms);
#endif

            {
                std::lock_guard<std::mutex> lck(m_mtx);
                if (!m_watched_paths.empty()) {
                    for (const auto& wp : m_watched_paths) {
                        spdlog::debug("Adding {} to watch list.", wp);
#ifdef __linux__
                        const int wfd = inotify_add_watch(inotify_fd, wp.c_str(), kWatchMask);
                        if (wfd == -1)
                            spdlog::warn("Unable to watch path '{}': {}", wp, std::strerror(errno));
                        else
                            watched_file_map[wfd] = wp;
#endif
                    }
                    m_watched_paths.clear();
                }
            }
        }

#ifdef __linux__
        for (const auto& [watch_fd, _] : watched_file_map)
            inotify_rm_watch(inotify_fd, watch_fd);
#endif
    } catch (const std::exception& e) {
        spdlog::error("file_notifier thread terminated with error: {}", e.what());
    }
}

std::vector<changed_file> file_notifier::files_changed()
{
    std::lock_guard<std::mutex> lck(m_mtx);
    std::vector<changed_file> changed;
    changed.swap(m_files_changed);
    return changed;
}
