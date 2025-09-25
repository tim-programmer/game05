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
    window_object(std::string_view caption, size_t screen_width, size_t screen_height, bool fullscreen = false);
    ~window_object();
    template<typename T = size_t> T width() const { return static_cast<T>(screen_width_); }
    template<typename T = size_t> T height() const { return static_cast<T>(screen_height_); } 
    void quit();
    bool create();
    void destroy();
    void clear() const;
    void set_dimensions(size_t screen_width, size_t screen_height) { screen_width_ = screen_width; screen_height_ = screen_height; }
    void set_caption(std::string_view caption) { caption_ = caption; }
    void set_clear_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void set_clear_color(float r, float g, float b, float a);
    void set_view_port(size_t x, size_t y, size_t width, size_t height);
    SDL_GLContext context() const { return context_; }
    SDL_Window* window() const { return window_; }
    void set_render_hook(std::function<void(*)(SDL_Renderer*)> fn);
    const std::string& glsl_version() const { return glsl_version_; }
    void swap();

    window_object& operator=(const window_object&) = default;
    window_object& operator=(window_object&&) = default;
private:
    void init();
    std::string caption_{ "Unamed Window" };
    size_t screen_width_{ 1024 };
    size_t screen_height_{ 768 };
    SDL_Window* window_{ nullptr };
    SDL_GLContext context_{ nullptr };
    std::string glsl_version_;
    bool initialised_{ false };
    bool fullscreen_{ true };

    float m_clear_color[4]{ 1.0f, 1.0f, 1.0f, 1.0f };
    size_t m_view_port[4]{ };

    window_object(const window_object&) = delete;
    window_object(window_object&&) = delete;
};

}
