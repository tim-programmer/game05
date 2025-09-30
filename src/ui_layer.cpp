#include "application.h"
#include "ui_layer.h"

ui_layer::ui_layer()
{
    auto& app{ core::application::get() };
    auto size{ app.getFramebufferSize() };
    m_surface = getSkiaInstance().CreateSurface(size.x, size.y);
    m_ez_render = std::make_unique<tr::ez_texture_renderer>(app.getGraphics());
    m_tex = app.getGraphics().create_empty_texture(size.x, size.y, tr::data_format::RGBA);

    // m_ui.reset(new ui::user_interface{ m_engine, "ui.cfg", m_width, m_height });

    // m_ui->set_stylesheet(css::parse_stylesheet("ui", tr::resource::load("ui.css")));

    // // Create a window to render the log information.
    // //m_ui->create_widget("border", tr::rect{ 0.0f, m_height * 0.8f, m_width, m_height }, glm::u8vec4{ 210, 180, 140, 255 }, 3.0f); // rgba(210, 180, 140, 1)
    
    // m_ui->create_widget("border", tr::rect{  0, static_cast<int>(m_height * 0.8f), static_cast<int>(m_width * 0.8f), m_height }, "class", "scroll-border");
    // auto log_window = m_ui->create_widget("text", tr::rect{  0, static_cast<int>(m_height * 0.8f), static_cast<int>(m_width * 0.8f), m_height }.inset(12), "class", "scroll-text");

    // log_window->message("Testing 1 2 3.");
    // log_window->message("a. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("b. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("c. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("e. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("f. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("g. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("h. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("i. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("j. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("k. Lorem ipsum dolor sit <tspan fill=\"red\">amet</tspan>, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");

}

void ui_layer::onEvent(const core::event& evt)
{
//    const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());
    (void) evt;
}

void ui_layer::onUpdate(double delta)
{
    (void) delta;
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

void ui_layer::onRender()
{
    auto canvas = m_surface->getCanvas();
    canvas->clear(SK_ColorTRANSPARENT);

    draw(canvas);

    SkPaint p2;
    p2.setAntiAlias(true);
    p2.setColor(SK_ColorCYAN);
    p2.setStyle(SkPaint::kFill_Style);
    canvas->drawRect(SkRect{ 200, 200, 300, 250 }, p2);

    // Update texture with new canvas data.
    auto& app{ core::application::get() };
    auto size{ app.getFramebufferSize() };
    m_tex->update(size.x, size.y, m_surface->getPixels());

    // Render texture.
    m_ez_render->render(m_tex);

    // Render UI
//    m_ui->render();

}

ui_layer::~ui_layer()
{
    getSkiaInstance().Shutdown();

    // m_ui->destroy();
    m_ez_render->destroy();
}
