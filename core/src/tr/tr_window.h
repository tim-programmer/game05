#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <SDL3/SDL.h>

namespace tr {

class window_object final
{
public:
    window_object();
    window_object(std::string_view caption, bool fullscreen = false);
    ~window_object();
    void quit();
    bool create(int width, int height);
    void destroy();
    void clear() const;
    void set_caption(std::string_view caption) { m_caption = caption; }
    SDL_GLContext getContext() const { return m_context; }
    SDL_Window* getWindow() const { return m_window; }
    void set_render_hook(std::function<void(*)(SDL_Renderer*)> fn);
    const std::string& glsl_version() const { return m_glsl_version; }
    void swap();

    window_object& operator=(const window_object&) = default;
    window_object& operator=(window_object&&) = default;
private:
    void init();
    std::string m_caption{ "Un-named Window" };
    SDL_Window* m_window{ nullptr };
    SDL_GLContext m_context{ nullptr };
    std::string m_glsl_version;
    bool m_initialised{ false };
    bool m_fullscreen{ true };

    window_object(const window_object&) = delete;
    window_object(window_object&&) = delete;
};

}
