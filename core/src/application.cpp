#include <glm/glm.hpp>
#include <SDL3/SDL.h>
#include "core_util.h"
#include "application.h"

namespace core {

    application::application(const application_info& info)
        : m_graphics(info.m_graphics_resources)
    {
        if(application::m_instance != nullptr) {
            log_throw("Attempt to crrate multiple application instances.");
        }
        application::m_instance = this;
        initialize(info);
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

        m_graphics.setViewport(glm::ivec2(0, 0), glm::ivec2(info.m_width, info.m_height));
    }

    void application::terminate()
    {
        m_layers.clear();
        
        m_graphics.destroy();

        // Clean up window
        m_main_window.destroy();
        m_main_window.quit();
    }

    double application::getTime() const
    {
        // time in nanoseconds
        SDL_Time ticks;
        if(SDL_GetCurrentTime(&ticks)) {
            double flt_time{ ticks / 1000000000.0 };
            return flt_time;
        } else {
            log_throw("Call to SDL_GetCurrentTime failed with error {}", SDL_GetError());
        }
        return 0;
    }

    application::MouseButtonFlags application::getMouseState(float& x, float& y) const
    {
        return static_cast<MouseButtonFlags>(SDL_GetMouseState(&x, &y));
    }

    glm::vec2 application::getFramebufferSize()
    {
        int width = 0;
        int height = 0;
        if(!SDL_GetWindowSize(m_main_window.getWindow(), &width, &height)) {
            log_throw("Call to SDL_GetWindowSize() failed '{}'", SDL_GetError());
        }
        return glm::vec2(static_cast<float>(width), static_cast<float>(height));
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
                } else if(e.type == SDL_EVENT_WINDOW_RESIZED) {
                    // auto width = e.window.data1;
                    // auto height = e.window.data2;
                    resize = true;
                    // XXX evt.setType(event::type::resize).setWidth(width).setHeight(height);
                } else if(e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(m_main_window.getWindow())) {
                    stop();
                } else if(e.type == SDL_EVENT_KEY_UP) {
                    if(e.key.scancode == SDL_SCANCODE_R) {
                    } else if(e.key.scancode == SDL_SCANCODE_C) {
                        static bool cull{ false };
                        cull = !cull;
                        m_graphics.enableCulling(cull);
                        spdlog::info("Culling was {}.", cull ? "disabled" : "enabled");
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

            if(SDL_GetWindowFlags(m_main_window.getWindow()) & SDL_WINDOW_MINIMIZED) {
                SDL_Delay(10);
                continue;
            }

            if(resize) {
                auto size = getFramebufferSize();
                m_graphics.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                //m_graphics.setViewport(glm::ivec2(0, 0), glm::ivec2(size.x, size.y));
                for(const auto& layer : m_layers) {
                    layer->onResize(static_cast<int>(size.x), static_cast<int>(size.y));
                }
            }

            // Update layers
            for(const auto& layer : m_layers) {
                layer->onUpdate(delta_time);
            }

            m_graphics.setViewport(glm::ivec2(0, 0), getFramebufferSize());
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
