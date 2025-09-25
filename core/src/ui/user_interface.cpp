#include <algorithm>

#include <spdlog/spdlog.h>

#include "resource.h"

#include "user_interface.h"
#include "border_widget.h"
#include "text_widget.h"

namespace ui {

    user_interface::user_interface(tr::pipeline_factory& engine, std::string_view config, int width, int height)
        : m_tex(engine.create_empty_texture(width, height, tr::data_format::UINT32))
        , m_ez_render(std::make_unique<tr::ez_texture_renderer>(engine, true))
        , m_surface(getSkiaInstance().CreateSurface(width, height))
        , m_width(width)
        , m_height(height)
    {
        nlohmann::json ui_config = tr::resource::load_json(config);
        (void) ui_config;

        m_tex->swizzle(tr::texture_object::swizzles::BLUE, tr::texture_object::swizzles::GREEN, tr::texture_object::swizzles::RED, tr::texture_object::swizzles::ALPHA);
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

    void user_interface::render()
    {
        bool needs_canvas_update{ false };
        auto canvas = m_surface->getCanvas();

        // check for widgets that might have changed.
        for(auto w : m_widgets) {
            if(w->is_changed()) {
                needs_canvas_update = true;
            }
        }

         if(needs_canvas_update) {
            canvas->clear(SK_ColorTRANSPARENT);
            needs_canvas_update = false;
            for(auto w : m_widgets) {
                // for a new canvase true if things definitely have changed.
                if(w->render(canvas)) {
                    needs_canvas_update = true;
                }
            }

            if(needs_canvas_update) {
                // We should enforce alpha blend here.
                m_tex->update(m_width, m_height, m_surface->getPixels());
            }
        }
        
        m_ez_render->render(m_tex);
    }

    void user_interface::resize(int width, int height)
    {
        m_width = width;
        m_height = height;
        
        m_surface->Resize(m_width, m_height);

        for(auto w : m_widgets) {
            w->resize(width, height);
        }
    }

    void user_interface::destroy()
    {
        m_ez_render->destroy();
    }

    // Factory function to create widgets.
    widget_ptr user_interface::create_widget(std::string_view name, const tr::rect& rect, std::string_view attr_name, std::string_view attr_value)
    {
        css::property p;
        if(m_stylesheet.has_value()) {
            m_stylesheet.value().match_attribute(p, attr_name, attr_value);
        }

        widget_ptr widgetp{ nullptr };
        if(name == "border") {
            widgetp = std::shared_ptr<widget>(new border_widget{ rect, p });
        } else if(name == "text") {
            widgetp = std::shared_ptr<widget>(new text_widget{ rect, p });
        }

        if(!widgetp) {
            spdlog::critical("Unknown widget requested: {}", name);
            throw std::runtime_error("");
        }

        // widgetp->set_zorder(zorder);

        // Add the widget to the list ...
        m_widgets.emplace_back(widgetp);
        // ... then sort the list based on z-order.
        std::stable_sort(m_widgets.begin(), m_widgets.end(), std::less<widget_ptr>{ } );

        return widgetp;
    }
}
