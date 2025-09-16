#pragma once

#include <argparse/argparse.hpp>

#include "tr_window.h"
#include "ez_texture_render.h"
#include "skia_instance.h"

#include "user_interface.h"

class application
{
public:
    explicit application(const argparse::ArgumentParser& args, int verbosity);
    
    void initialize();
    bool update();
    void terminate();

    // Giving some sub-systems there own initializers to make things look cleaner.
    void ui_initialize();
    void rl_initialize();
private:
    tr::pipeline_factory m_engine;
    tr::window_object m_main_window;
    nlohmann::json m_game_data;
    std::unique_ptr<UI::user_interface> m_ui;
    int m_width{ 800 };
    int m_height{ 600 };
    bool m_windowed{ false };
    int m_verbosity{ 0 };

    // @@@ for testing
    std::unique_ptr<tr::ez_texture_renderer> m_ez_render;
    SkiaInstance::SurfacePtr m_surface;
    tr::texture_object_ptr m_tex;
};
