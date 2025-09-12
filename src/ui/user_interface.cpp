#include <algorithm>

#include <spdlog/spdlog.h>

#include "resource.h"

#include "skia_instance.h"

#include "user_interface.h"
#include "border_widget.h"
#include "text_widget.h"

namespace UI {

    struct basic_vt
    {
        glm::vec3 pos;
        glm::vec2 tex;
    };

    void update_vertex_buffer(tr::vertex_object& vto, int width, int height)
    {
        const float half_w = static_cast<float>(width) / 2.0f;
        const float half_h = static_cast<float>(height) / 2.0f;

        const basic_vt vertex_data[6] = {
            { { -half_w, -half_h, 0.0f }, { 0.0f, 0.0f } },
            { { -half_w,  half_h, 0.0f }, { 0.0f, 1.0f } },
            { {  half_w,  half_h, 0.0f }, { 1.0f, 1.0f } },
            { {  half_w,  half_h, 0.0f }, { 1.0f, 1.0f } },
            { {  half_w, -half_h, 0.0f }, { 1.0f, 0.0f } },
            { { -half_w, -half_h, 0.0f }, { 0.0f, 0.0f } },
        };

        vto.update(tr::vertex_object::update_type::vertex, 0, vertex_data, 6, sizeof(basic_vt));
    }

    user_interface::user_interface(tr::pipeline_factory& engine, std::string_view config, int width, int height)
        : m_pipeline_factory(engine)
        // , m_canvas(tvg::SwCanvas::gen())
        , m_tex(engine.create_empty_texture(width, height, tr::data_format::UINT32))
        , m_vto(engine.create_vertex_object())
        , m_width(width)
        , m_height(height)
    {
        nlohmann::json ui_config = tr::resource::load_json(config);
        (void) ui_config;
        (void) m_pipeline_factory;

        m_ui_buffer.resize(m_width * m_height);
        // m_surface = getSkiaInstance().CreatSsurface(width, height);
       
        tr::vertex_format_list_t vertex_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "user_interface:basic_vt:pos", 0, 3, tr::data_format::FLOAT32, offsetof(basic_vt, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "user_interface:basic_vt:tex", 1, 2, tr::data_format::FLOAT32, offsetof(basic_vt, tex) },
        };

        m_vto.add<basic_vt>(vertex_fmt);
        m_vto.build(false);

        update_vertex_buffer(m_vto, m_width, m_height);

        // invert the color order for the texture.
        m_tex->swizzle(tr::texture_object::swizzles::ALPHA, tr::texture_object::swizzles::BLUE, tr::texture_object::swizzles::GREEN, tr::texture_object::swizzles::RED);
    }

    user_interface::~user_interface()
    {
    }

    bool user_interface::handle_event(SDL_Event& evt)
    {
        bool handled = false;
        // XXX
        for(auto& w : m_widgets) {
            // Test if mouse position is in bounds and pass that state to the widget.
            float x = 0;
            float y = 0;
            (void) SDL_GetMouseState(&x, &y);
            const bool in_bounds = x >= w->bounds().x1<float>() && x <= w->bounds().x2<float>() && y >= w->bounds().y1<float>() && y <= w->bounds().y2<float>();
            handled |= w->handle_event(evt, in_bounds);
        }
        return handled;
    }

    void user_interface::update()
    {
        // XXX
    }

// void draw(SkCanvas* canvas)
// {
//     const SkScalar scale = 256.0f;
//     const SkScalar R = 0.45f * scale;
//     const SkScalar TAU = 6.2831853f;
//     SkPath path;
//     path.moveTo(R, 0.0f);
//      for (int i = 1; i < 7; ++i) {
//         SkScalar theta = 3 * i * TAU / 7;
//         path.lineTo(R * cos(theta), R * sin(theta));
//     }
//     path.close();
//     SkPaint p;
//     p.setAntiAlias(true);
//     canvas->translate(0.5f * scale, 0.5f * scale);
//     canvas->drawPath(path, p);
// }

    void user_interface::render(tr::shader_object&)
    {
        // bool needs_canvas_update{ false };
        // auto canvas = m_surface->getCanvas();
        // canvas->clear(SK_ColorWHITE);

        // SkPaint p;
        // p.setColor(SK_ColorCYAN);
        // canvas->drawRect(SkRect{ 0, 0, 1000, 1000 }, p);

        //draw(canvas);

        // check for widgets that might have changed.
        // for(auto w : m_widgets) {
        //     if(w->is_changed()) {
        //         needs_canvas_update = true;
        //     }
        // }

        // if(needs_canvas_update) {
        //     needs_canvas_update = false;
            // for(auto w : m_widgets) {
            //     // for a new canvase true if things definitely have changed.
            //     if(w->render(canvas)) {
            //         // needs_canvas_update = true;
            //     }
            // }

            // if(needs_canvas_update) {
            //     // m_canvas->draw(true);
            //     // m_canvas->sync();
            // }
        // }


        
        
        // Render texture
        // m_tex->update(m_width, m_height, m_ui_buffer.data());
        // shader.apply();
        // shader.bind_texture({ "texture1" }, m_tex);

        // m_vto.bind();
        // m_tex->bind();
        // m_vto.draw();
    }

    void user_interface::resize(int width, int height)
    {
        m_width = width;
        m_height = height;
        update_vertex_buffer(m_vto, m_width, m_height);

        for(auto w : m_widgets) {
            w->resize(width, height);
        }
    }

    // Factory function to create widgets.
    widget_ptr user_interface::create_widget(std::string_view name, const tr::rect& rect, int zorder, std::any param)
    {
        widget_ptr widgetp{ nullptr };
        if(name == "border") {
            widgetp = std::shared_ptr<widget>(new border_widget{ rect, param });
        } else if(name == "text") {
            widgetp = std::shared_ptr<widget>(new text_widget{ rect, param });
        }

        if(!widgetp) {
            spdlog::critical("Unknown widget requested: {}", name);
            std::exit(1);
        }

        widgetp->set_zorder(zorder);

        // Add the widget to the list ...
        m_widgets.emplace_back(widgetp);
        // ... then sort the list based on z-order.
        std::stable_sort(m_widgets.begin(), m_widgets.end(), std::less{ });

        return widgetp;
    }
}
