#include "ps_editor.h"

#include <spdlog/spdlog.h>

#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "imgui_stdlib.h"

#include "application.h"
#include "core_util.h"
#include "spell_path.h"
#include "debug_icons.h"

namespace debug {

    particle_system_editor::particle_system_editor()
        : m_anim_scene_buffer(std::make_unique<tr::framebuffer>(core::application::get().getGraphics().createFramebuffer(512, 512)))
        , m_particle_system(core::application::get().getGraphics())
        , m_debug_wireframe(core::application::get().getGraphics().createWireFrame(
            tr::debug::wireframe::shape::sphere,
            glm::vec3(0.0f),
            glm::vec3(0.5f, 0.5f, 0.5f),
            // glm::vec3(-0.5f, -0.5f, -0.5f),
            // glm::vec3(0.5f, 0.5f, 0.5f),
            glm::vec4(1.0f, 0.0f, 0.0f, 1.0f)))
        , m_axis_wireframe(core::application::get().getGraphics().createWireFrame(
            tr::debug::wireframe::shape::axis,
            glm::vec3(0.0f),
            glm::vec3(1.0f),
            glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)))
    {
        auto emitter = std::make_unique<tr::particles::emitter>(&m_particle_system);
        emitter->setEmitterShape(tr::particles::emitter::emitter_shape::sphere)
            .setEmissionRate(10.0f) // particles per second
            .setEmitterSpread(0.0f)
            .setEmitterRadius(0.5f)
            .setEmitterPosition(glm::vec3(0.0f, 0.0f, 0.0f))
            .setEmitterDimensions(glm::vec3(1.0f, 1.0f, 1.0f))
            .setEmitterLifeTime(0.0f);
        
        emitter->setParticleInitialSpeed(0.5f)
            .setParticleInitialSpeed(1.0f)
            .setParticleSize(glm::vec2(0.2f, 0.2f))
            .setParticleLifeTime(2.0f)
            .setParticleDirection(glm::vec3(1.0f, 0.0f, 0.0f))
            .setParticleNormal(glm::vec3(0.0f, 1.0f, 0.0f))
            .setParticleRadius(1.0f)
            .setParticlePathType(tr::particles::particle_path_type::PARTICLE_PATH_DEFAULT);

        m_particle_system.setLifeTime(0.0f); // infinite lifetime
        m_particle_system.addEmitter(std::move(emitter));
        m_particle_system.addColorStop(glm::vec4(1.0f, 0.5f, 0.0f, 1.0f), 0.0f); // orange at start
        m_particle_system.addColorStop(glm::vec4(1.0f, 1.0f, 0.0f, 0.5f), 0.5f); // yellow at mid-life
        m_particle_system.addColorStop(glm::vec4(1.0f, 1.0f, 1.0f, 0.0f), 1.0f); // transparent white at end

        m_anim_scene_buffer->setClearColor(0.3f, 0.3f, 0.3f, 1.0f);
        m_anim_scene_buffer->setBufferClear(tr::buffer_bits::color | tr::buffer_bits::depth);
        m_anim_scene_buffer->enableDepthTest(true);

        glm::vec3 center(0, 0, 0);
        float radius = 2.0f;
        glm::vec3 normal(0, 1, 0);  // Circle in XZ plane
        float arc_fraction = 0.75f;
        int num_circle_points = 50;
        int num_curve_points = 50;

        glm::vec3 target(4, 0, 4);
        // int num_line_points = 30;
        // auto spellPath = GenerateSpellPath(center, radius, normal, arc_fraction, num_circle_points, target, num_line_points);
        auto spellPath = GenerateSpellPathSmooth(center, radius, normal, arc_fraction, num_circle_points, target, num_curve_points);
        // std::vector<glm::vec3> particle_path = {
            // glm::vec3(0.0f, 0.0f, 0.0f),
            // glm::vec3(1.0f, 2.0f, 0.0f),
            // glm::vec3(2.0f, 0.0f, 1.0f),
            // glm::vec3(3.0f, 1.0f, 0.0f),
            // glm::vec3(4.0f, 0.0f, -1.0f),
            // glm::vec3(5.0f, 0.0f, 0.0f)
        // };
        m_particle_system.setParticlePath(std::move(spellPath));

        m_icon_atlas = debug::GetDebugIconTextureAtlas();

        m_texture_editor.setOnSelect([this](const std::string& tfile, const tr::texture_object_ptr& tex) {
            spdlog::debug("Switched particle system texture to file {}", tfile);
            this->m_particle_system.setTexture(tex);
        });
    }

    void particle_system_editor::init()
    {
        // called after imgui is initialised in parent.
        m_texture_editor.init();
    }

    bool particle_system_editor::onEvent(const core::event& evt, bool swallowed)
    {
        const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());

        if(e->type == SDL_EVENT_MOUSE_WHEEL) {
            float scroll_y = static_cast<float>(e->wheel.y);
            float distance = m_anim_camera.getDistance();
            // Zoom speed
            distance = glm::clamp(distance - scroll_y * 0.5f, 1.0f, 100.0f);
            m_anim_camera.setDistance(distance);
            m_camera_dirty = true;
            swallowed = true;
        }

        return swallowed;
    }

    void particle_system_editor::onUpdate(float delta)
    {
        if(!m_pause_animation) {
            m_particle_system.onUpdate(delta);
        }

        if(m_camera_dirty) {
            m_particle_system.setProjection(m_anim_camera.getProjectionMatrix());
            m_particle_system.setView(m_anim_camera.getViewMatrix());
            m_camera_dirty = false;
        }
    }

    void particle_system_editor::onRender()
    {
        // Resize the framebuffer if needed.
        auto content_size = ImGui::GetContentRegionAvail();
        if(content_size.x != m_anim_scene_buffer->width<float>() || content_size.y != m_anim_scene_buffer->height<float>()) {
            // enforce a minimum size
            m_anim_scene_buffer->resize(
                static_cast<size_t>(content_size.x < 16 ? 16 : content_size.x), 
                static_cast<size_t>(content_size.y < 16 ? 16 : content_size.y)
            );
        }

        ImGui::Begin("Particle System Editor", &m_shown);
        ImGui::Text("Particle Count: %zu", m_particle_system.getParticleCount());
        ImGui::SameLine();
        ImGui::Text("%s", m_particle_system.isStopped() ? "(Stopped)" : "(Running)");

        auto uvs_reset = m_icon_atlas->getUVs("reload_button");
        if(ImGui::ImageButton("Reset", 
            m_icon_atlas->id(), 
            ImVec2{ static_cast<float>(uvs_reset.size.x), static_cast<float>(uvs_reset.size.y) }, 
            ImVec2{ uvs_reset.u0, uvs_reset.v0 }, 
            ImVec2{ uvs_reset.u1, uvs_reset.v1 })
        ) {
            spdlog::info("Resetting particle system");
            m_particle_system.reset();
        }
        ImGui::SameLine();

        auto uvs_play = m_icon_atlas->getUVs("play_button");
        auto uvs_pause = m_icon_atlas->getUVs("pause_button");
        ImVec2 img_size, img_uv0, img_uv1;
        if(m_pause_animation) {
            img_size = ImVec2(static_cast<float>(uvs_play.size.x), static_cast<float>(uvs_play.size.y));

            img_uv0 = ImVec2(uvs_play.u0, uvs_play.v0);
            img_uv1 = ImVec2(uvs_play.u1, uvs_play.v1);
        } else {
            img_size = ImVec2(static_cast<float>(uvs_pause.size.x), static_cast<float>(uvs_pause.size.y));

            img_uv0 = ImVec2(uvs_pause.u0, uvs_pause.v0);
            img_uv1 = ImVec2(uvs_pause.u1, uvs_pause.v1);
        }
        
        if(ImGui::ImageButton("Play/Pause Button", m_icon_atlas->id(), img_size, img_uv0, img_uv1)) {
            m_pause_animation = !m_pause_animation;
        }
        ImGui::SameLine();

        static float time_step = 1.0f / 60.0f;

        auto uvs_step = m_icon_atlas->getUVs("step-forward");
        if(ImGui::ImageButton("Step", 
            m_icon_atlas->id(), 
            ImVec2{ static_cast<float>(uvs_step.size.x), static_cast<float>(uvs_step.size.y) }, 
            ImVec2{ uvs_step.u0, uvs_step.v0 }, 
            ImVec2{ uvs_step.u1, uvs_step.v1 })
        ) {
            spdlog::info("Stepping particle system");
            m_particle_system.onUpdate(time_step);
        }
        ImGui::SameLine();
        ImGui::SliderFloat("Time Step", &time_step, 0.001f, 1.0f, "%.3f seconds");

        // Animation debug info here
        // Show a dropdown box of all loaded animations.
        // Show buttons for play/pause/stop
        // Show checkboxes for various debug overlays (skeleton, bounding boxes, etc)
        // Show view buttons for top-down, side, front views and 3d.
        if(ImGui::Button("Side")) {
            m_anim_camera.setOrtho(-2.0f, -2.0f, 2.0f, 2.0f, -10.0f, 10.0f);
            glm::vec3 eye    = glm::vec3(2.0f, 0.0f, 0.0f);
            glm::vec3 center = glm::vec3(0.0f, 0.0f, 0.0f);
            glm::vec3 up     = glm::vec3(0.0f, 0.0f, 1.0f);

            glm::mat4 view = glm::lookAt(eye, center, up);
            m_anim_camera.setViewOverride(view);
            m_camera_dirty = true;
        }
        ImGui::SameLine();
        if(ImGui::Button("Top")) {
            m_anim_camera.setOrtho(-2.0f, -2.0f, 2.0f, 2.0f, -10.0f, 10.0f);
            glm::vec3 eye    = glm::vec3(0.0f, 2.0f, 0.0f);
            glm::vec3 center = glm::vec3(0.0f, 0.0f, 0.0f);
            glm::vec3 up     = glm::vec3(0.0f, 0.0f, -1.0f);
            glm::mat4 view = glm::lookAt(eye, center, up);
            m_anim_camera.setViewOverride(view);
            m_camera_dirty = true;
        }
        ImGui::SameLine();
        if(ImGui::Button("Front")) {
            m_anim_camera.setOrtho(-2.0f, -2.0f, 2.0f, 2.0f, -10.0f, 10.0f);
            glm::vec3 eye    = glm::vec3(0.0f, 0.0f, 2.0f);
            glm::vec3 center = glm::vec3(0.0f, 0.0f, 0.0f);
            glm::vec3 up     = glm::vec3(0.0f, 1.0f, 0.0f);
            glm::mat4 view = glm::lookAt(eye, center, up);
            m_anim_camera.setViewOverride(view);
            m_camera_dirty = true;
        }
        ImGui::SameLine();
        if(ImGui::Button("Perspective")) {
            m_anim_camera = tr::camera(60.0f, 1.0f, 0.1f, 100.0f);
            m_camera_dirty = true;
        }

        ImGui::Separator();
        ImGui::Text("Particle System Settings");

        ImGui::SliderFloat("Particle System Lifetime", &m_particle_system.lifeTime(), 0.0f, 60.0f, m_particle_system.lifeTime() == 0.0f ? "Infinite" : "%.1f seconds");
        int max_particles = static_cast<int>(m_particle_system.maxParticles());
        if(ImGui::SliderInt("Max Particles", &max_particles, 1, 10000, "%d particles", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic)) {
            m_particle_system.setMaxParticles(static_cast<size_t>(max_particles));
        }
        ImGui::Text("Color Stops:"); ImGui::SameLine(); ImGui::Button("Clear");
        for(size_t i = 0; i < m_particle_system.getColorStops().size(); ++i) {
            glm::vec4 color = m_particle_system.getColorStops()[i].color;
            float time = m_particle_system.getColorStops()[i].time;
            ImGui::PushID(static_cast<int>(i));
            ImGui::ColorEdit4("Color", glm::value_ptr(color), ImGuiColorEditFlags_NoInputs);
            ImGui::SameLine();
            ImGui::SliderFloat("Time", &time, 0.0f, 1.0f);
            m_particle_system.updateColorStop(i, color, time);
            ImGui::PopID();
        }
        if(ImGui::Button("Add Color Stop")) {
            m_particle_system.addColorStop(glm::vec4(1.0f), 1.0f);
        }

        ImGui::Separator();
        ImGui::Text("Emitter Settings");

        // XXX Need to do list of emitters here.
        auto& emitter = m_particle_system.getEmitters().front();

        // XXX preview of selected texture at 32x32?
        if(ImGui::Button("Select Texture")) {
            m_texture_editor.setShown(true);
        }

        const char* const emitter_shape[] = { "Point", "Sphere", "Circle", "Line", "Box", "Mesh" };
        if(ImGui::BeginCombo("##EmitterShape", emitter_shape[static_cast<size_t>(emitter->emitterShape())], ImGuiComboFlags_None)) {
            for(size_t n = 0; n < IM_ARRAYSIZE(emitter_shape); n++)
            {
                bool is_selected = (static_cast<size_t>(emitter->emitterShape()) == n); 
                if(ImGui::Selectable(emitter_shape[n], is_selected)) {
                    emitter->setEmitterShape(static_cast<tr::particles::emitter::emitter_shape>(n));
                }
                if(is_selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SliderAngle("Spread", &emitter->emitterSpread(), 0.0f, 360.0f);
        ImGui::SliderFloat("Emission Rate", &emitter->emissionRate(), 0.1f, 1000.0f);
        ImGui::SliderFloat3("Emitter Position", glm::value_ptr(emitter->emitterPosition()), -10.0f, 10.0f);
        if(emitter->emitterShape() == tr::particles::emitter::emitter_shape::sphere ||
            emitter->emitterShape() == tr::particles::emitter::emitter_shape::circle) {
            ImGui::SliderFloat("Emitter Radius", &emitter->emitterRadius(), 0.1f, 100.0f);
        }
        if(emitter->emitterShape() == tr::particles::emitter::emitter_shape::box) {
            ImGui::SliderFloat3("Emitter Dimensions", glm::value_ptr(emitter->emitterDimensions()), -10.0f, 10.0f);
        }

        ImGui::Separator();
        ImGui::Text("Particle Settings");

        const char* const path_types[] = { "Default", "Line", "Circle", "Spline", "Bézier", "Sphere", "Mesh", "Path" };
        if(ImGui::BeginCombo("##ParticlePathType", path_types[static_cast<size_t>(emitter->particlePathType())], ImGuiComboFlags_None)) {
            for(size_t n = 0; n < IM_ARRAYSIZE(path_types); n++)
            {
                bool is_selected = (static_cast<size_t>(emitter->particlePathType()) == n); 
                if(ImGui::Selectable(path_types[n], is_selected)) {
                    emitter->setParticlePathType(static_cast<tr::particles::particle_path_type>(n));
                }
                if(is_selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SliderFloat("Particle Life Time", &emitter->particleLifeTime(), 0.1f, 10.0f);
        ImGui::SliderFloat("Speed", &emitter->particleInitialSpeed(), 0.0f, 100.0f);
        ImGui::SliderFloat2("Size", glm::value_ptr(emitter->particleSize()), 0.1f, 10.0f);
        ImGui::SliderFloat("Radius", &emitter->particleRadius(), 0.1f, 10.0f);
        ImGui::SliderFloat3("Direction", glm::value_ptr(emitter->particleDirection()), -1.0f, 1.0f);
        ImGui::SliderFloat3("Normal", glm::value_ptr(emitter->particleNormal()), -1.0f, 1.0f);

        // Scoped draw to the animation scene framebuffer.
        {
            tr::scope_guard<tr::framebuffer> scope(*m_anim_scene_buffer);

            // Render the animation scene.
            m_particle_system.onRender();

            m_debug_wireframe.draw(m_anim_camera.getProjectionMatrix(), m_anim_camera.getViewMatrix());

            const int axis_size = 100;
            auto vp = core::application::get().getGraphics().createViewPortScope(0, 0, axis_size, axis_size);
            tr::scope_guard<tr::viewport> vp_guard(vp);
            m_axis_wireframe.draw(m_anim_camera.getProjectionMatrix(), m_anim_camera.getViewMatrix());
        }

        ImGui::End();

        ImGui::Begin("Animation View");
        // Render the FBO texture to an imgui window.
        // We disable frame padding to make the image button not have a button highlight border.
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
        // Implementation note. We use an ImageButton here rather than an Image so that the
        // ImGui window doesn't move when we click and drag around inside the animation view area.
        ImGui::ImageButton(
            "##AnimScene",
            (ImTextureID) m_anim_scene_buffer->getTextureId(), 
            ImGui::GetContentRegionAvail(), 
            ImVec2(0, 1), 
            ImVec2(1, 0)
        );
        const bool isHovered = ImGui::IsItemHovered();
        ImGui::PopStyleVar();

        ImGuiIO& io = ImGui::GetIO();
        if(isHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
            // XXX Handle panning.
            spdlog::debug("dx: {}, dy: {}", io.MouseDelta.x, io.MouseDelta.y);
            m_anim_camera.setTarget(io.MouseDelta.x, io.MouseDelta.y);
            m_camera_dirty = true;
        } else if(isHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            //m_anim_camera.
        } else if(isHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            // Handle left mouse dragging
            m_anim_camera.processMouseDrag(io.MouseDelta.x, io.MouseDelta.y);
            m_camera_dirty = true;
        }
        ImGui::End();

        if(m_texture_editor.shown()) {
            m_texture_editor.onRender();
        }
    }

} // namespace debug