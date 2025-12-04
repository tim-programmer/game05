#include <algorithm>

#include <spdlog/spdlog.h>

#include "resource.h"

#include "user_interface.h"
#include "border_widget.h"
#include "text_widget.h"

double getTime()
{
    SDL_Time ticks;
    if(SDL_GetCurrentTime(&ticks)) {
        double flt_time{ ticks / 1000000000.0 };
        return flt_time;
    }
    log_throw("Call to SDL_GetCurrentTime failed with error {}", SDL_GetError());
    return 0;
}

namespace ui {

    user_interface::user_interface(std::string_view config, int width, int height)
        : m_width(width)
        , m_height(height)
    {
        nlohmann::json ui_config = tr::resource::load_json(config);
        (void) ui_config;
    }

    user_interface::~user_interface()
    {
    }

    bool user_interface::onEvent(const SDL_Event& evt)
    {
        bool handled = false;
        // XXX
        for(auto& w : m_widgets) {
            // Test if mouse position is in bounds and pass that state to the widget.
            float x = 0;
            float y = 0;
            (void) SDL_GetMouseState(&x, &y);
            const bool in_bounds = x >= w->bounds().left() && x <= w->bounds().right() && y >= w->bounds().top() && y <= w->bounds().bottom();
            handled |= w->onEvent(evt, in_bounds);
        }
        return handled;
    }

    void user_interface::onUpdate(double delta)
    {
        for(auto& w : m_widgets) {
            w->onUpdate(delta);
        }
    }

    bool user_interface::onRender(SkCanvas* canvas)
    {
        bool needs_canvas_update{ false };

        // check for widgets that might have changed.
        for(auto w : m_widgets) {
            if(w->is_changed()) {
                needs_canvas_update = true;
            }
        }

         if(needs_canvas_update) {
            const auto start_time = getTime();
            for(auto w : m_widgets) {
                w->onRender(canvas);
            }
            const auto end_time = getTime();
            spdlog::debug("UI rendered in {:.3f} ms", (end_time - start_time) * 1000.0);
            return true;
        }
        
        return false;
    }

    void user_interface::onResize(int width, int height)
    {
        m_width = width;
        m_height = height;
        
        for(auto w : m_widgets) {
            w->onResize(width, height);
        }
    }

    void user_interface::onDestroy()
    {
    }

    widget_ptr user_interface::createWidget(std::string_view name, css::element_configuration&& properties)
    {
        widget_ptr widgetp{ nullptr };
        if(name == "border") {
            widgetp = std::shared_ptr<widget>(new border_widget{ std::move(properties) });
        } else if(name == "text") {
            widgetp = std::shared_ptr<widget>(new text_widget{ std::move(properties) });
        } else if(name == "button") {
            widgetp = std::shared_ptr<widget>(new text_widget{ std::move(properties) });
        }

        if(!widgetp) {
            log_throw("Unknown widget requested: {}", name);
        }

        addWidget(widgetp);
        return widgetp;
    }

    // Factory function to create widgets.
    widget_ptr user_interface::createWidget(std::string_view name, const tr::rect& rect, std::string_view type, std::string_view value)
    {
        css::property_context ctx;
        css::element_configuration properties;

        if(m_stylesheet.has_value()) {
            css::selector_type stype{ css::selector_type::sNone };
            if(type == "class") {
                stype = css::selector_type::sClass;
            } else if(type == "id") {
                stype = css::selector_type::sId;
            } else if(type == "tag") {
                stype = css::selector_type::sTag;
            } else {
                log_throw("Unknown selector type '{}'", type);
            }

            auto rulep = m_stylesheet.value().match_by(stype, value);
            if(rulep) {
                rulep->getProperties().usedValue(ctx, properties);
            }
        }
        properties.m_x = rect.x1<float>();
        properties.m_y = rect.y1<float>();
        properties.m_width = rect.width<float>();
        properties.m_height = rect.height<float>();
        return createWidget(name, std::move(properties));
    }
}
