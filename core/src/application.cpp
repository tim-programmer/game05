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

        if(!m_main_window.create(info.m_width, info.m_height)) {
            log_throw("Unable to create a main program window!");
        }

        m_graphics.enableDebugging(true);

        if(info.m_verbosity > 3) {
            auto extentions = m_graphics.list_extensions();
            spdlog::info("Number of graphics API extensions: {}", extentions.size());
            size_t n = 0;
            for(auto& ext : extentions) {
                spdlog::info("Extension {}: {}", n++, ext);
            }
        }

        m_graphics.setViewport(glm::ivec2(0, 0), glm::ivec2(info.m_width, info.m_height));

        tr::color_target_description alpha_blend_desc {
            .m_blend_enabled = true,
            .m_src_color_blend_factor = tr::blend_factor::src_alpha,
            .m_dst_color_blend_factor = tr::blend_factor::one_minus_src_alpha,
            .m_src_alpha_blend_factor = tr::blend_factor::src_alpha,
            .m_dst_alpha_blend_factor = tr::blend_factor::one_minus_src_alpha,
            .m_color_blend_op = tr::blend_op::add,
            .m_alpha_blend_op = tr::blend_op::add,
        };
        tr::color_target_ptr alpha_blend_ct{ m_graphics.create_color_target(alpha_blend_desc) };
        alpha_blend_ct->apply();
    }

    void application::terminate()
    {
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

    glm::vec2 application::getFramebufferSize()
    {
        int width = 0;
        int height = 0;
        if(!SDL_GetWindowSize(m_main_window.getWindow(), &width, &height)) {
            log_throw("Call to SDL_GetWindowSize() failed '{}'", SDL_GetError());
        }
        return glm::vec2(static_cast<float>(width), static_cast<float>(height));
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

            SDL_Event e;
            while(SDL_PollEvent(&e)) {
                event evt;

                if(e.type == SDL_EVENT_QUIT) {
                    // End the main loop
                    stop();
                } else if(e.type == SDL_EVENT_WINDOW_RESIZED) {
                    auto width = e.window.data1;
                    auto height = e.window.data2;
                    m_graphics.setViewport(glm::ivec2(0, 0), glm::ivec2(width, height));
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
                for(const auto& layer : m_layers) {
                    layer->onEvent(evt);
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

            // Update layers
            for(const auto& layer : m_layers) {
                layer->onUpdate(delta_time);
            }

            m_graphics.setViewport(glm::ivec2(0, 0), getFramebufferSize());
            // XXX we should cache the clear color and just set once.
            m_graphics.clear(glm::vec4{ 0.0f, 0.0f, 0.0f, 1.0f }, tr::pipeline_factory::clear_mask::all);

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
