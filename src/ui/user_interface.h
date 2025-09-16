#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "tr_pipeline_factory.h"
#include "ez_texture_render.h"
#include "geometry.h"

#include "skia_instance.h"
#include "widget.h"

namespace UI {

    struct border_widget_desc
    {
        glm::u8vec4 m_color;
        float m_thickness;
        float m_border_radius;
    };

    class user_interface
    {
    public:
        user_interface(tr::pipeline_factory& pipeline_factory, std::string_view config, int width, int height);
        ~user_interface();

        bool handle_event(SDL_Event& evt);
        void update();
        void render();
        void resize(int width, int height);
        void destroy();

        // Factory function to create widgets.
        widget_ptr create_widget(std::string_view name, const tr::rect& rect, int zorder = 0, std::any param = std::any{ });
    private:
        std::vector<widget_ptr> m_widgets;
        tr::texture_object_ptr m_tex;
        /// @brief  The vertex object used to render the frame buffer.
        std::unique_ptr<tr::ez_texture_renderer> m_ez_render;
        SkiaInstance::SurfacePtr m_surface;
        int m_width{ 0 };
        int m_height{ 0 };
    };

}