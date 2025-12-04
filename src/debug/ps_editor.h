#pragma once

#include "tr/tr_camera.h"
#include "tr/tr_framebuffer.h"
#include "tr/particles/particles.h"
#include "tr/tr_debug.h"

#include "texture_editor.h"

#include "events.h"

namespace debug {

    class particle_system_editor
    {
    public:
        particle_system_editor();
        ~particle_system_editor() = default;
        void init();
        void onRender();
        bool onEvent(const core::event& evt, bool swallowed);
        void onUpdate(float delta);
        constexpr bool shown() const { return m_shown; }
        void setShown(bool en = true) { m_shown = en; }
    private:
        bool m_shown{ false };
        bool m_pause_animation{ true };
        bool m_camera_dirty{ true };
        tr::camera m_anim_camera;
        tr::framebuffer_ptr m_anim_scene_buffer;
        tr::particles::particle_system m_particle_system;

        tr::debug::wireframe m_debug_wireframe;
        tr::debug::wireframe m_axis_wireframe;
        
        tr::texture_atlas_ptr m_icon_atlas;

        texture_editor m_texture_editor;
    };

} // namespace debug