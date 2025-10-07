#pragma once 

#include "layer.h"
#include "ez_texture_render.h"
#include "skia_instance.h"

#include "user_interface.h"

class ui_layer final : public core::layer 
{
public:
    ui_layer();
    ~ui_layer();
    void onEvent(const core::event& evt);
    void onUpdate(double delta);
    void onRender();
private:
    std::unique_ptr<ui::user_interface> m_ui;
    std::unique_ptr<tr::ez_texture_renderer> m_ez_render;
    SkiaInstance::SurfacePtr m_surface;
    tr::texture_object_ptr m_tex;

    ui::widget_ptr m_log_window;
};