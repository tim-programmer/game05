#include <chrono>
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
#include <string.h>
#endif

#include "core_util.h"
#include "file_notifier.h"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {
std::jthread& get_thread(file_notifier& that)
{
    static std::jthread fn_thrd(&file_notifier::operator(), &that);
    return fn_thrd;
}
}

/// @brief Add a path to be watched and notify events on.
/// @param[in] path The path to watch.
/// @param[in] recursive If this is true then all the folders under the 
///   parent path are also added to be watched. If recursive is false then
///   only the specified path is watched.
void file_notifier::watch(std::string_view path, bool recursive)
{
    std::vector<std::string> watched_paths;
    watched_paths.emplace_back(path);
    if(recursive) {
        for(const fs::directory_entry& de : fs::recursive_directory_iterator(path)) {
            if(de.is_directory()) {
                watched_paths.emplace_back(de.path());
            }
        }
    }

    std::lock_guard<std::mutex> lck(m_mtx);
    m_watched_paths.swap(watched_paths);
}


file_notifier::file_notifier()
{
    // Create the notifier thread and run it.
    (void) get_thread(*this);
}

file_notifier::~file_notifier()
{
    // Get the thread and wait for it to exit.
    auto& thrd = get_thread(*this);
    thrd.request_stop();
    thrd.join();
}

void file_notifier::operator()(std::stop_token stoken)
{
#ifdef __linux__
    const int inotify_fd = inotify_init();
    std::map<int, std::string> fd_to_path;
    fd_set read_set;

    if(inotify_fd == -1) {
        spdlog::critical("inotify_init failed to return a valid handle. Resource issues?");
        throw std::runtime_error("");
    }
#endif

    std::map<int, std::string> watched_file_map;

    while(!stoken.stop_requested()) {
#ifdef __linux__
        FD_ZERO(&read_set);
        FD_SET(inotify_fd, &read_set);
        timeval tv{ 0, 100000 };
        // n.b. "+ 1" is required for select since the first argument is the highest descriptor in any set + 1.
        if(select(inotify_fd + 1, &read_set, nullptr, nullptr, &tv) > 0) {
            size_t bufsiz = sizeof(inotify_event) + NAME_MAX + 1;
            std::vector<uint8_t> read_buffer;
            read_buffer.resize(bufsiz);
            inotify_event* event = (inotify_event*) read_buffer.data();
            const ssize_t nbytes{ read(inotify_fd, read_buffer.data(), bufsiz) };
            fmt::print("nbytes: {}({}), event.mask: {}, event.wd: {}, event.len: {}, event.name: {}\n", nbytes, sizeof(event), event->mask, event->wd, event->len, std::string(event->name, event->len));
            if(nbytes < 0) {
                log_throw("error on read from inotify: {} {}", strerror(errno), errno);
            }
            if(static_cast<std::size_t>(nbytes) >= sizeof(inotify_event)) {
                // fmt::print("event {}\n", watched_file_map[event->wd]);
                const std::string& path{ watched_file_map[event->wd] };
                if(event->mask & IN_IGNORED) {
                    spdlog::warn("removing path '{}' from watch list.", watched_file_map[event->wd]);
                    // IN_IGNORED means that the file was removed from the watch list.
                    watched_file_map.erase(event->wd);
                    const int fd = inotify_add_watch(inotify_fd, path.c_str(), IN_MODIFY);
                    if(fd >= 0) {
                        watched_file_map[fd] = path;
                    }
                } else {
                    spdlog::info("File changed: {}/{}", watched_file_map[event->wd], std::string{ event->name, ::strlen(event->name) });
                    unsigned mask = 0;
                    if(event->mask & IN_CREATE) {
                        mask |= changed_file::mask::file_created;
                    }
                    if(event->mask & IN_DELETE) {
                        mask |= changed_file::mask::file_deleted;
                    }
                    if(event->mask & IN_MODIFY) {
                        mask |= changed_file::mask::file_modified;
                    }

                    std::lock_guard<std::mutex> lck(m_mtx);
                    m_files_changed.emplace_back(changed_file{ std::string{ event->name, ::strlen(event->name) }, mask });
                }
            }
        }

#else
        // XXX
#endif

        {
            std::lock_guard<std::mutex> lck(m_mtx);
            if(m_watched_paths.size() > 0) {
                for(const auto& wp : m_watched_paths) {
                    spdlog::debug("Adding {} to watch list.", wp);
#ifdef __linux__
                    const int wfd{ inotify_add_watch(inotify_fd, wp.c_str(), IN_MODIFY | IN_CREATE) };
                    if(wfd == -1) {
                        spdlog::warn("Unable to watch path '{}': {}", wp, strerror(errno));
                    } else {
                        watched_file_map[wfd] = wp;
                    }
#else
                    // XXX
#endif
                }
                m_watched_paths.clear();
            }
        }

        // Nothing in the file map so sleep and wait.
        //if(watched_file_map.empty()) {
            // Sleep for one second.
            std::this_thread::sleep_for(100ms);
        //}

    } // while(running)

    for(auto& [write_fd, _] : watched_file_map) {
#ifdef __linux__
        inotify_rm_watch(inotify_fd, write_fd);
#else
        // XXX
#endif
    }
}

std::vector<changed_file> file_notifier::files_changed()
{
    std::lock_guard<std::mutex> lck(m_mtx);
    std::vector<changed_file> changed;
    changed.swap(m_files_changed);
    return changed;
}
