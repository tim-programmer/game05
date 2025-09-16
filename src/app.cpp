#include <stacktrace>

#include <spdlog/spdlog.h>

#include "resource.h"
#include "tr_pipeline_factory.h"

#include "css/css_parser.h"

#include "rl/rl_map.h"

#include "app.h"

application::application(const argparse::ArgumentParser& args, int verbosity)
    : m_engine("graphics.cfg")
    , m_width(args.get<int>("-w"))
    , m_height(args.get<int>("-h"))
    , m_windowed(args.get<bool>("--windowed"))
    , m_verbosity(verbosity)
{
    tr::resource::set_resource_path(args.get<std::string>("-r"));
}

void application::initialize()
{
    // Load resources here
    m_game_data = tr::resource::load_json("game.cfg");

    // Create graphics api factory
    m_engine.load();
    m_engine.enable_debugging(true);

    const auto& window_name{ m_game_data["window_name"].get<std::string>() };
    m_main_window = m_engine.create_window(window_name, m_width, m_height, !m_windowed);

    if(!m_main_window.create()) {
        throw std::runtime_error("");
    }

    if(m_verbosity > 3) {
        auto extentions = m_engine.list_extensions();
        spdlog::info("Number of graphics API extensions: {}", extentions.size());
        size_t n = 0;
        for(auto& ext : extentions) {
            spdlog::info("Extension {}: {}", n++, ext);
        }
    }

    m_main_window.set_view_port(0, 0, m_width, m_height);
    m_main_window.set_clear_color(0.2f, 0.2f, 0.2f, 1.0f);

    tr::color_target_description alpha_blend_desc {
        .m_blend_enabled = true,
        .m_src_color_blend_factor = tr::blend_factor::src_alpha,
        .m_dst_color_blend_factor = tr::blend_factor::one_minus_src_alpha,
        .m_src_alpha_blend_factor = tr::blend_factor::src_alpha,
        .m_dst_alpha_blend_factor = tr::blend_factor::one_minus_src_alpha,
        .m_color_blend_op = tr::blend_op::add,
        .m_alpha_blend_op = tr::blend_op::add,
    };
    tr::color_target_ptr alpha_blend_ct{ m_engine.create_color_target(alpha_blend_desc) };
    alpha_blend_ct->apply();

    //@@ testing
    m_surface = getSkiaInstance().CreateSurface(m_width, m_height);
    m_ez_render = std::make_unique<tr::ez_texture_renderer>(m_engine);
    m_tex = m_engine.create_empty_texture(m_width, m_height, tr::data_format::RGBA);
    //@@ testing - ends

    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////
    // RL TESTING
    // file_notifier notifier;
    // notifier.watch(resource_path);

    // rl::dungeon_map map1;
    // nlohmann::json map_control = tr::resource::load_json("map.json");
    // map1.generate(map_control.value("width", 128), map_control.value("height", 128), map_control);
    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////

    // bool show_imgui{ false };

    // init_imgui(main_window);

    
    // CSS::lexer lex{ tr::resource::load("ui.css") };
    // for(auto& tok : lex.tokens()) {
    //     //spdlog::debug("token: {}; str: {}", static_cast<int>(tok.m_id), tok.get_string_utf8());
    //     //spdlog::debug("token: {}", tok);
    //     fmt::print("token: {:f}\n", tok);
    // }
    /*auto stylesheet =*/ //css::parse_stylesheeet(tr::resource::load("ui.css"));
    //css::parse_stylesheeet("@keyframes crystalShimmer { 25% { border-color: #6a5acd; } }");
    //css::parse_stylesheeet(tr::resource::load("ui.css"));
    //css::parse_stylesheeet(".fire-border::before {content: '🔥 ⚡ 🔥 ⚡ 🔥 ⚡ 🔥 ⚡ 🔥 ⚡ 🔥 ⚡ 🔥 ⚡ 🔥 ⚡ 🔥';");
    // css::parse_stylesheeet(".scroll-border {border: 3px solid #d2b48c;}");
    css::parse_stylesheeet(".scroll-border {linear-gradient(135deg, rgba(210, 180, 140, 0.1) 0%, transparent 70%)}");

    ui_initialize();
}

void application::ui_initialize()
{
    m_ui.reset(new UI::user_interface{ m_engine, "ui.cfg", m_width, m_height });

    // Create a window to render the log information.
    //m_ui->create_widget("border", tr::rect{ 0.0f, m_height * 0.8f, m_width, m_height }, glm::u8vec4{ 210, 180, 140, 255 }, 3.0f); // rgba(210, 180, 140, 1)
    
    m_ui->create_widget("border", tr::rect{  0, static_cast<int>(m_height * 0.8f), static_cast<int>(m_width * 0.8f), m_height }, 0, UI::border_widget_desc{ glm::u8vec4{ 210, 180, 140, 255 }, 3.f, 3.f });
    auto log_window = m_ui->create_widget("text", tr::rect{  0, static_cast<int>(m_height * 0.8f), static_cast<int>(m_width * 0.8f), m_height }.inset(12), 1);

    log_window->message("Testing 1 2 3.");
    log_window->message("a. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("b. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("c. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("e. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("f. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("g. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("h. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("i. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("j. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    log_window->message("k. Lorem ipsum dolor sit <tspan fill=\"red\">amet</tspan>, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");

}

void draw(SkCanvas* canvas)
{
    const SkScalar scale = 256.0f;
    const SkScalar R = 0.45f * scale;
    const SkScalar TAU = 6.2831853f;
    SkPath path;
    path.moveTo(R, 0.0f);
    for (int i = 1; i < 7; ++i) {
        SkScalar theta = 3 * i * TAU / 7;
        path.lineTo(R * cos(theta), R * sin(theta));
    }
    path.close();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SK_ColorLTGRAY);
    canvas->translate(0.5f * scale, 0.5f * scale);
    canvas->drawPath(path, p);
}

/// @brief Run all the update processes.
/// @return false to terminate the application. 
/// @return true to continue execution.
bool application::update()
{
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        if(e.type == SDL_EVENT_QUIT) {
            //End the main loop
            return false;
        } else if(e.type == 4) {
            m_width = e.window.data1;
            m_height = e.window.data2;

            m_main_window.set_dimensions(m_width, m_height);
            m_main_window.set_view_port(0, 0, m_width, m_height);
            m_surface->Resize(m_width, m_height);

        } else if(e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(m_main_window.window())) {
            return false;
        }
    }

    auto canvas = m_surface->getCanvas();
    canvas->clear(SK_ColorTRANSPARENT);

    draw(canvas);

    SkPaint p2;
    p2.setAntiAlias(true);
    p2.setColor(SK_ColorCYAN);
    p2.setStyle(SkPaint::kFill_Style);
    canvas->drawRect(SkRect{ 200, 200, 300, 250 }, p2);

    // Update texture with new canvas data.
    m_tex->update(m_width, m_height, m_surface->getPixels());

    // clear main window.
    m_main_window.clear();

    // Render texture.
    m_ez_render->render(m_tex);

    // Render UI
    m_ui->render();

    m_main_window.swap();
    return true;
}

/// @brief Run all the required clean-up operations.
void application::terminate()
{
    getSkiaInstance().Shutdown();

    m_ui->destroy();
    m_ez_render->destroy();
    m_engine.destroy();

    // //Clean up imgui
    // ImGui_ImplOpenGL3_Shutdown();
    // ImGui_ImplSDL3_Shutdown();
    // ImGui::DestroyContext();
    
    // Clean up window
    m_main_window.destroy();
    m_main_window.quit();
}
