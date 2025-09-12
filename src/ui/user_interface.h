#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "tr_pipeline_factory.h"
#include "geometry.h"

#include "widget.h"

namespace UI {

    struct border_widget_desc
    {
        glm::u8vec4 m_color;
        float m_thickness;
    };

    class user_interface
    {
    public:
        user_interface(tr::pipeline_factory& pipeline_factory, std::string_view config, int width, int height);
        ~user_interface();

        bool handle_event(SDL_Event& evt);
        void update();
        void render(tr::shader_object& shader);
        void resize(int width, int height);

        // Factory function to create widgets.
        widget_ptr create_widget(std::string_view name, const tr::rect& rect, int zorder = 0, std::any param = std::any{ });
    private:
        tr::pipeline_factory& m_pipeline_factory;
        std::vector<widget_ptr> m_widgets;
        std::vector<uint32_t> m_ui_buffer;
        tr::texture_object_ptr m_tex;
        /// @brief  The vertex object used to render the frame buffer.
        tr::vertex_object m_vto;
        sk_sp<SkSurface> m_surface;
        int m_width{ 0 };
        int m_height{ 0 };
    };

}