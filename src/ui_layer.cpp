#include "application.h"
#include "ui_layer.h"

#include "tr/resource.h"
#include "css_parser.h"

ui_layer::ui_layer()
{
    auto& app{ core::application::get() };
    auto size{ app.getFramebufferSize() };
    m_surface = getSkiaInstance().CreateSurface(size.x, size.y);
    m_ez_render = std::make_unique<tr::ez_texture_renderer>(app.getGraphics(), true);
    m_tex = app.getGraphics().create_empty_texture(size.x, size.y, tr::data_format::RGBA);

    m_ui.reset(new ui::user_interface{ "ui.cfg", static_cast<int>(size.x), static_cast<int>(size.y) });

    // auto stylesheet = css::parse_stylesheet("ui", tr::resource::load("ui.css"));
    // if(stylesheet.has_value()) {
    //     m_ui->setStyleSheet(stylesheet.value());
    // }

    // Create a window to render the log information.
    //m_ui->createWidget("border", tr::rect{  0, static_cast<int>(size.y * 0.8f), static_cast<int>(size.x * 0.8f), static_cast<int>(size.y) }, "class", "scroll-border");

    css::element_configuration bw;
    bw.m_x = 0;
    bw.m_y = size.y * 0.8f;
    bw.m_width = size.x * 0.8f;
    bw.m_height = size.y * 0.2f;
    bw.m_draw_border = true;
    bw.m_margin[0] = bw.m_margin[1] = bw.m_margin[2] = bw.m_margin[3] = 0.0f;
    bw.m_border[0] = bw.m_border[1] = bw.m_border[2] = bw.m_border[3] = 3.0f;
    bw.m_border_line_style[0] = css::css_line_style::solid;
    bw.m_border_color[0] = 0xff87ceeb;
    bw.m_border_radius_h[0] = bw.m_border_radius_h[1] = 3.0f;
    bw.m_border_radius_v[0] = bw.m_border_radius_v[1] = 3.0f;
    bw.m_draw_bkgnd = true;
    bw.m_padding[0] = bw.m_padding[1] = bw.m_padding[2] = bw.m_padding[3] = 8.0f;
    bw.m_background_color = 0x807f7f7f;
    //bw.m_draw_bkgnd = true;
    bw.m_zindex = 1;
    m_log_window = m_ui->createWidget("text", std::move(bw));

    m_log_window->message("Testing 1 2 3.");
    m_log_window->message("a. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("b. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("c. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("e. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("f. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("g. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("h. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("i. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("j. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    m_log_window->message("k. Lorem ipsum dolor sit <tspan fill=\"red\">amet</tspan>, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
}

void ui_layer::onEvent(const core::event& evt)
{
    const SDL_Event* e = static_cast<const SDL_Event*>(evt.getEvent());
    m_ui->onEvent(*e);
}

void ui_layer::onUpdate(double delta)
{
    static double acc_time{ 0 };
    static int counter{ 0 };
    acc_time += delta;
    if(acc_time > 1.0) {
        acc_time = 0;
        m_log_window->message(std::format("Another second passes... {}", ++counter));
    }

    m_ui->onUpdate(delta);
}

// void draw(SkCanvas* canvas)
// {
//     const SkScalar scale = 256.0f;
//     const SkScalar R = 0.45f * scale;
//     const SkScalar TAU = 6.2831853f;
//     SkPath path;
//     path.moveTo(R, 0.0f);
//     for (int i = 1; i < 7; ++i) {
//         SkScalar theta = 3 * i * TAU / 7;
//         path.lineTo(R * cos(theta), R * sin(theta));
//     }
//     path.close();
//     SkPaint p;
//     p.setAntiAlias(true);
//     p.setColor(SK_ColorLTGRAY);
//     canvas->translate(0.5f * scale, 0.5f * scale);
//     canvas->drawPath(path, p);
// }

void ui_layer::onRender()
{
    auto canvas = m_surface->getCanvas();
    canvas->clear(SK_ColorTRANSPARENT);

    // draw(canvas);

    // SkPaint p2;
    // p2.setAntiAlias(true);
    // p2.setColor(SK_ColorCYAN);
    // p2.setStyle(SkPaint::kFill_Style);
    // canvas->drawRect(SkRect{ 200, 200, 300, 250 }, p2);

    // // Update texture with new canvas data.
    // auto& app{ core::application::get() };
    // auto size{ app.getFramebufferSize() };
    // m_tex->update(size.x, size.y, m_surface->getPixels());

    // Render UI
    if(m_ui->onRender(canvas)) {
        // If UI changed, update texture.
        auto& app{ core::application::get() };
        auto size{ app.getFramebufferSize() };
        m_tex->update(size.x, size.y, m_surface->getPixels());
    }

    // Render texture.
    m_ez_render->render(m_tex);
}

ui_layer::~ui_layer()
{
    getSkiaInstance().Shutdown();

    m_ui->onDestroy();
    m_ez_render->destroy();
}
