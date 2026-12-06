#include <algorithm>
#include <iterator>

#include <glm/glm.hpp>
#include <SDL3/SDL.h>
#include "core_util.h"
#include "application.h"

namespace core {

    application::application(const application_info& info)
        : m_graphics(info.m_graphics_resources)
    {
        if (application::m_instance != nullptr)
            log_throw("Attempt to create multiple application instances.");
        application::m_instance = this;
        try {
            initialize(info);
        } catch (...) {
            terminate();
            throw;
        }
    }

    application::~application()
    {
        terminate();
    }

    void application::initialize(const application_info& info)
    {
        // Create graphics api factory
        m_graphics.load();

        m_main_window = m_graphics.createWindow(info.m_name, info.m_fullscreen);
        m_graphics.setWindowSize(info.m_width, info.m_height);

        if(!m_main_window.create(info.m_width, info.m_height)) {
            log_throw("Unable to create a main program window!");
        }

        m_graphics.enableDebugging(true);

        if(info.m_verbosity > 3) {
            auto extentions = m_graphics.listExtensions();
            spdlog::info("Number of graphics API extensions: {}", extentions.size());
            size_t n = 0;
            for(auto& ext : extentions) {
                spdlog::info("Extension {}: {}", n++, ext);
            }
        }

        const auto drawable = getFramebufferSize();
        m_graphics.setWindowSize(drawable.x, drawable.y);
        m_graphics.setViewport(glm::ivec2(0), drawable);
    }

    void application::terminate()
    {
        m_layers.clear();
        m_graphics.destroy();

        // Clean up window
        m_main_window.destroy();
        m_main_window.quit();
        if (application::m_instance == this)
            application::m_instance = nullptr;
    }

    double application::getTime() const
    {
        return static_cast<double>(SDL_GetTicksNS()) / 1000000000.0;
    }

    application::MouseButtonFlags application::getMouseState(float& x, float& y) const
    {
        return static_cast<MouseButtonFlags>(SDL_GetMouseState(&x, &y));
    }

    glm::ivec2 application::getWindowSize() const
    {
        glm::ivec2 size;
        if (!SDL_GetWindowSize(m_main_window.getWindow(), &size.x, &size.y))
            log_throw("SDL_GetWindowSize failed: {}", SDL_GetError());
        return size;
    }

    glm::ivec2 application::getFramebufferSize() const
    {
        glm::ivec2 size;
        if (!SDL_GetWindowSizeInPixels(m_main_window.getWindow(), &size.x, &size.y))
            log_throw("SDL_GetWindowSizeInPixels failed: {}", SDL_GetError());
        return size;
    }

    void application::postMessage(const app_message& msg) 
    {
        std::lock_guard lock{ m_message_queue_mutex };
        m_message_queue.emplace_back(msg);
    }

    bool application::pollMessage(const std::string& layer, app_message& msg)
    {
        std::lock_guard lock{ m_message_queue_mutex };
        // if(!m_message_queue.empty()) {
        //     spdlog::debug("application::pollMessage({}): {} messages in queue", layer, m_message_queue.size());
        // }
        for(auto it = m_message_queue.begin(); it != m_message_queue.end(); ++it) {
            if(it->m_layer == layer) {
                msg = *it;
                m_message_queue.erase(it);
                return true;
            }
        }
        return false;
    }

    std::vector<app_message> application::takeMessages(const std::string& layer)
    {
        std::lock_guard lock{ m_message_queue_mutex };
        const auto first = std::stable_partition(m_message_queue.begin(), m_message_queue.end(),
            [&](const app_message& message) { return message.m_layer != layer; });
        std::vector<app_message> messages(std::make_move_iterator(first), std::make_move_iterator(m_message_queue.end()));
        m_message_queue.erase(first, m_message_queue.end());
        return messages;
    }

    void application::stop() noexcept
    {
        m_running = false;
    }

    void application::run()
    {
        m_running = true;

        auto last_time = getTime();

        while(m_running) {
// #ifdef __EMSCRIPTEN__
//     // For an Emscripten build we are disabling file-system access, so let's not attempt to do a fopen() of the imgui.ini file.
//     // You may manually call LoadIniSettingsFromMemory() to load settings from your own storage.
//     io.IniFilename = nullptr;
//     EMSCRIPTEN_MAINLOOP_BEGIN {
// #else // !__EMSCRIPTEN__
//     while(running) {
// #endif // __EMSCRIPTEN__

            bool resize{ false };

            SDL_Event e;
            while(SDL_PollEvent(&e)) {
                event evt;

                if(e.type == SDL_EVENT_QUIT) {
                    // End the main loop
                    stop();
                } else if ((e.type == SDL_EVENT_WINDOW_RESIZED || e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED
                    || e.type == SDL_EVENT_WINDOW_RESTORED) && e.window.windowID == SDL_GetWindowID(m_main_window.getWindow())) {
                    resize = true;
                } else if(e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(m_main_window.getWindow())) {
                    stop();
                } else if(e.type == SDL_EVENT_KEY_UP) {
                    if(e.key.scancode == SDL_SCANCODE_R) {
                    } else if (e.key.scancode == SDL_SCANCODE_C) {
                        static bool cull{ false };
                        cull = !cull;
                        m_graphics.enableCulling(cull);
                        spdlog::info("Culling was {}.", cull ? "enabled" : "disabled");
                    }
                }

                evt.setEvent(&e);
                bool swallowed{ false };
                // Reverse iterate layers for event handling
                for(auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
                    auto& layer = *it;
                    swallowed |= layer->onEvent(evt, swallowed);
                    // spdlog::debug("Event {} was {} by layer {}.", e.type, swallowed ? "swallowed" : "not swallowed", layer->name());
                }
                evt.setEvent(nullptr);
            }

			const auto current_time = getTime();
			const auto delta_time = glm::clamp(current_time - last_time, 0.001, 0.1);
			last_time = current_time;

            if (SDL_GetWindowFlags(m_main_window.getWindow()) & SDL_WINDOW_MINIMIZED) {
                SDL_Delay(10);
                continue;
            }

            const auto drawable = getFramebufferSize();
            const auto window = getWindowSize();
            if (drawable.x <= 0 || drawable.y <= 0 || window.x <= 0 || window.y <= 0) {
                SDL_Delay(10);
                continue;
            }

            if (resize) {
                m_graphics.setWindowSize(drawable.x, drawable.y);
                for (const auto& layer : m_layers)
                    layer->onResize(window.x, window.y);
            }

            // Update layers
            for (const auto& layer : m_layers)
                layer->onUpdate(delta_time);

            m_graphics.setViewport(glm::ivec2(0, 0), drawable);
            // XXX we should cache the clear color and just set once.
            m_graphics.clear(glm::vec4{ 0.0f, 0.0f, 0.0f, 1.0f }, tr::graphics_api::clear_mask::all);

            // Render layers.
            for(const auto& layer : m_layers) {
                layer->onRender();
            }

            m_main_window.swap();
// #ifdef __EMSCRIPTEN__
//     EMSCRIPTEN_MAINLOOP_END;
// #endif // __EMSCRIPTEN__
        }
    }
}
