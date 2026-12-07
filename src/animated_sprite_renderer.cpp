#include "animated_sprite_renderer.h"

#include "application.h"
#include "core_util.h"
#include "ink.h"

namespace {
    const char* const vertex_shader_src = R"(
        #version 330 core
        layout(location = 0) in vec2 aPosition;         // Per-vertex position
        layout(location = 1) in vec2 aTexcoord;         // Per-vertex texture coordinate  
        uniform mat4 uProjection;
        uniform mat4 uView;
        uniform vec2 uPositionOffset;
        uniform float uLean;
        uniform float uFoot;
        out vec2 vTexcoord;
        void main() {
            vTexcoord = aTexcoord;
            vec2 position = aPosition;
            position.x += uLean * (uFoot - position.y);
            gl_Position = uProjection * uView * vec4(position + uPositionOffset, 0.0, 1.0);
        })";

    const char* const fragment_shader_src = R"(
        #version 330 core
        in vec2 vTexcoord;
        uniform vec4 uColor;
        out vec4 FragColor;
        uniform sampler2D uTexture;
        void main() {
            FragColor = texture(uTexture, vTexcoord) * uColor;
        })";
}

namespace renderer {

    sprite_info::sprite_info(float ox, float oy, const glm::vec2& scale, const glm::vec2& advance, tr::texture_object_ptr texture, const nlohmann::json& j)
        : m_vto(core::application::get().getGraphics().createVertexObject())
        , m_scale(scale)
        , m_advance(advance)
        , m_texture(texture)
    {
        const float twidth = m_texture->width<float>();
        const float theight = m_texture->height<float>();

        // Parse JSON to initialize sprite_info
        for(auto& [name, anim] : j.items()) {
            if(anim.is_object()) {
                sprite_drawable drawable;
                drawable.width = anim.value("width", 16);
                drawable.height = anim.value("height", 16);

                if(anim.contains("origin") && anim["origin"].is_array() && anim["origin"].size() >= 2) {
                    drawable.ox = anim["origin"][0].get<float>();
                    drawable.oy = anim["origin"][1].get<float>();
                } else {
                    drawable.ox = ox;
                    drawable.oy = oy;
                }
                drawable.ox *= scale.x;
                drawable.oy *= scale.y;

                if(anim.contains("loop") && anim["loop"].is_boolean()) {
                    drawable.m_loop = anim["loop"].get<bool>();
                }
                
                drawable.frame_duration = anim.value("frame_duration", 1.0f);
                spdlog::debug("frame duration for animation '{}' is {}", name, drawable.frame_duration);
                if(anim.contains("rect") && anim["rect"].is_array()) {
                    for(const auto& frame : anim["rect"]) {
                        const float x = frame[0].get<float>();
                        const float y = frame[1].get<float>();
                        drawable.texcoords.emplace_back(glm::vec4(
                            x / twidth,
                            (theight - y) / theight,
                            (x + static_cast<float>(drawable.width)) / twidth,
                            (theight - (y + static_cast<float>(drawable.height))) / theight
                        ));
                    }
                    m_animations[name] = drawable;
                } else {
                    log_throw("Sprite info JSON animation '{}' missing rect array.", name);
                }
            } else {
                log_throw("Sprite info JSON animation '{}' is not an object.", name);
            }
        }

        build_vto();
    }

    void sprite_info::build_vto()
    {
        // Setup vertex object
        // XXX if we have a json we should pass it to createVertexObject()
        tr::vertex_format_list_t vertex_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "pos", 0, 2, tr::data_format::FLOAT32, offsetof(vertex_data, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "tex", 1, 2, tr::data_format::FLOAT32, offsetof(vertex_data, tex) },
        };
        m_vto.add<vertex_data>(vertex_fmt);

        // tr::vertex_format_list_t instance_fmt{
        //     // attribute 0 is the position
        //     tr::vertex_format{ "offset", 2, 2, tr::data_format::FLOAT32, offsetof(instance_data, offset) },
        //     // attribute 1 is the texture co-ordinates.
        //     tr::vertex_format{ "color",  3, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(instance_data, color) },
        // };
        // instance_fmt[0].m_divisor = 1; // advance per instance
        // instance_fmt[1].m_divisor = 1; // advance per instance
        // m_vto.add<instance_data>(instance_fmt);

        // not indexed.
        m_vto.build(false);
        m_vto.setPrimitive(tr::primitive::triangle_strips);
    }

    void sprite_instance::setAnimation(const std::string& name)
    {
        if(m_info == nullptr) {
            log_throw("Sprite instance has no associated sprite info to set animation on.");
        }
        auto anim = m_info->m_animations.find(name);
        if (anim != m_info->m_animations.end()) {
            m_current_animation_it = anim;
            m_current_frame = 0;
            m_anim_start_time = m_info->m_shared_time_acc;
            m_playing = true;
        }
    }

    void sprite_instance::resetAnimation()
    {
        if (m_info == nullptr)
            log_throw("Sprite instance has no associated sprite info to reset animation on.");
        m_current_animation_it = m_info->m_animations.cbegin();
        m_current_frame = 0;
        m_anim_start_time = m_info->m_shared_time_acc;
        m_playing = false;
    }

    void sprite_instance::onUpdate(float)
    {
        if(m_current_animation_it == m_info->m_animations.cend()) {
            log_throw("Sprite info has no current animation set.");
        }
        
        if(!m_playing) {
            return;
        }
        
        // Advance each instance against the shared clock, but relative to when its
        // own animation was started. Instances started together stay in lockstep,
        // while late-started animations play from their own beginning.
        auto duration = m_current_animation_it->second.frame_duration;
        const auto& texcoords = m_current_animation_it->second.texcoords;
        if (texcoords.empty())
            return;
        
        if(duration > 0.0f) {
            const float elapsed = m_info->m_shared_time_acc - m_anim_start_time;
            std::size_t calculated_frame = static_cast<std::size_t>(elapsed / duration) % texcoords.size();
            
            // For non-looping animations, check if we've finished
            if(m_current_animation_it->second.m_loop == false) {
                float total_duration = duration * texcoords.size();
                if(elapsed >= total_duration) {
                    m_playing = false;
                    m_current_frame = texcoords.size() - 1; // Stay on last frame
                    // Emit signal that animation finished
                    onAnimationFinished.emit(m_current_animation_it->first);
                    return;
                }
            }
            
            m_current_frame = calculated_frame;
        }
    }

    void animated_sprites::createSprite(std::string_view name, const nlohmann::json& j)
    {
        auto& gfx = core::application::get().getGraphics();
        tr::texture_object_ptr texture;
        std::string texture_uniform_name{ "uTexture" };

        if(j.contains("texture")) {
            if(j["texture"].is_string()) {
               texture = gfx.createTexture(j["texture"].get<std::string>());
            } else if(j["texture"].is_object()) {
                // Handle texture object case
                texture = gfx.createTextureFromJson(j["texture"]);
                if(j["texture"].contains("uniform_name") && j["texture"]["uniform_name"].is_string()) {
                    texture_uniform_name = j["texture"]["uniform_name"].get<std::string>();
                }
            } else {
                log_throw("Animated Sprites Renderer texture field is not a string or object.");
            }
        } else {
            log_throw("Animated Sprites Renderer missing texture field.");
        }

        addSprite(name, j, texture, texture_uniform_name);
    }

    void animated_sprites::createSprite(std::string_view name, const image& picture, glm::vec2 origin)
    {
        // Rows go bottom-up, like the files loaded with inverted = true that the texture coordinates expect.
        const auto width = static_cast<std::size_t>(picture.getWidth());
        const auto height = static_cast<std::size_t>(picture.getHeight());
        const auto& pixels = picture.getData();
        std::vector<uint8_t> flipped(pixels.size());
        for (std::size_t row = 0; row < height; ++row)
            std::copy_n(pixels.begin() + static_cast<std::ptrdiff_t>((height - 1 - row) * width * 4), width * 4, flipped.begin() + static_cast<std::ptrdiff_t>(row * width * 4));
        auto texture = core::application::get().getGraphics().createTextureFromMemory(flipped, width, height, 4, tr::data_format::RGBA);
        const nlohmann::json j {
            { "origin", { origin.x, origin.y } },
            { "animations", { { "still", { { "width", width }, { "height", height }, { "rect", nlohmann::json::array({ nlohmann::json::array({ 0, 0 }) }) } } } } }
        };
        addSprite(name, j, texture, "uTexture");
    }

    void animated_sprites::addSprite(std::string_view name, const nlohmann::json& j, tr::texture_object_ptr texture, const std::string& texture_uniform_name)
    {
        float ox{ 0 };
        float oy{ 0 };
        if(j.contains("origin") && j["origin"].is_array() && j["origin"].size() >= 2) {
            ox = j["origin"][0].get<float>();
            oy = j["origin"][1].get<float>();
        }

        glm::vec2 scale{ 1.0f, 1.0f };
        if(j.contains("scale")) {
            if(j["scale"].is_number()) {
                scale.x = scale.y = j["scale"].get<float>();
            } else if(j["scale"].is_array() && j["scale"].size() >= 2) {
                scale.x = j["scale"][0].get<float>();
                scale.y = j["scale"][1].get<float>();
            }
        }

        glm::vec2 advance{ 0.0f, 0.0f };
        if(j.contains("advance")) {
            if(j["advance"].is_number()) {
                advance.x = advance.y = j["advance"].get<float>();;
            } else if(j["advance"].is_array() && j["advance"].size() >= 2) {
                advance.x = j["advance"][0].get<float>();
                advance.y = j["advance"][1].get<float>();
            }
        }

        m_shader->apply();
        if(j.contains("animations") && j["animations"].is_object()) {
            auto sprite = m_sprites.emplace(std::make_pair(std::string{ name }, std::make_unique<sprite_info>(ox, oy, scale, advance, texture, j["animations"])));
            if(!sprite.second) {
                log_throw("Animated Sprites Renderer sprite '{}' already exists.", name);
            }
            sprite.first->second->m_texture_id = m_shader->getUniformId(texture_uniform_name);
            sprite.first->second->m_pos_offset_id = m_shader->getUniformId("uPositionOffset");
            sprite.first->second->m_color_id = m_shader->getUniformId("uColor");
            sprite.first->second->m_lean_id = m_shader->getUniformId("uLean");
            sprite.first->second->m_foot_id = m_shader->getUniformId("uFoot");
        }
    }

    animated_sprites::animated_sprites()
    {
        auto& gfx = core::application::get().getGraphics();

        // if(j.contains("shader")) {
        //     // Load shader from JSON configuration
        //     auto& shader_def = j["shader"];
        //     if(!shader_def.contains("name")) {
        //         log_throw("Animated Sprites Renderer shader definition missing name field.");
        //     }
        //     m_shader = gfx.createShader(shader_def["name"].get<std::string>(), shader_def);
        // }

        if(!m_shader) {
            // Fall back to default shader
            std::vector<std::map<std::string, std::string>> shader_list;
            std::map<std::string, std::string> vs;
            vs["type"] = "vertex";
            vs["shader"] = vertex_shader_src;
            std::map<std::string, std::string> fs;
            fs["type"] = "fragment";
            fs["shader"] = fragment_shader_src;
            shader_list.emplace_back(vs);
            shader_list.emplace_back(fs);
            m_shader = gfx.createShader("animated_sprite_shader", shader_list);
            //default_intialize = true;
        } else {
            // XXX Deal with uniforms from json.
        }
    }

    /// @brief Build the vertex data for the animated sprites.
    void sprite_info::build_vertices()
    {
        // Build vertex data for each sprite
        std::vector<vertex_data> vertices;
        m_vto_offset = vertices.size();
        m_foot = 0.0f;
        for(auto& [name, drawable] : m_animations) {
            drawable.start_vertex_index = vertices.size() - m_vto_offset;
            // Create a quad for each frame in the animation
            for(const auto& coord : drawable.texcoords) {
                const float sprite_width = drawable.width * m_scale.x;
                const float sprite_height = drawable.height * m_scale.y;
                
                // Center the sprite, then offset by origin from tile top-left
                // Origin is interpreted as offset from tile center
                const float x = -sprite_width * 0.5f + drawable.ox;
                const float y = -sprite_height * 0.5f + drawable.oy;
                const float w = sprite_width * 0.5f + drawable.ox;
                const float h = sprite_height * 0.5f + drawable.oy;
                m_foot = std::max(m_foot, h);
                
                vertices.emplace_back(vertex_data{
                    glm::vec2(x, y),
                    glm::vec2(coord.x, coord.y)
                });
                vertices.emplace_back(vertex_data{
                    glm::vec2(x, h),
                    glm::vec2(coord.x, coord.w)
                });
                vertices.emplace_back(vertex_data{
                    glm::vec2(w, y),
                    glm::vec2(coord.z, coord.y)
                });
                vertices.emplace_back(vertex_data{
                    glm::vec2(w, h),
                    glm::vec2(coord.z, coord.w)
                });
            }
        }
        m_vto.update<vertex_data>(0, vertices);
        
        // std::vector<instance_data> instances;
        // for(auto& instance : m_instances) {
        //     instances.emplace_back(instance_data{ instance->getPosition(), instance->getColor() });
        // }
        // m_vto.update<instance_data>(1, instances);

    }

    void sprite_info::onUpdate(float delta)
    {
        if(m_data_dirty) {
            build_vertices();
            m_data_dirty = false;
        }
        
        // Update shared time accumulator
        m_shared_time_acc += delta;
        
        // Update all instances with the current delta
        for(std::size_t index = 0; index < m_instances.size(); ++index) {
            m_instances[index]->onUpdate(delta);
        }
    }

    sprite_instance* sprite_info::createInstance()
    {
        // Instance data is drawn via uniforms, not the vertex buffer, so no
        // vertex rebuild is required when an instance is created.
        m_instances.emplace_back(std::make_unique<sprite_instance>(*this));
        return m_instances.back().get();
    }

    void animated_sprites::destroyInstance(sprite_instance* instance)
    {
        if(instance == nullptr) {
            log_throw("animated_sprites::destroyInstance called with null instance -- use after free");
        }
        for(auto& [_, info] : m_sprites) {
            auto it = std::find_if(info->m_instances.begin(), info->m_instances.end(),
                [instance](const sprite_inst_ptr& ptr) {
                    return ptr.get() == instance;
                });
            if(it != info->m_instances.end()) {
                info->m_instances.erase(it);
                return;
            }
        }
        log_throw("Animated Sprites Renderer destroyInstance: instance not found.");
    }

    void animated_sprites::onUpdate(float delta)
    {
        for (auto& [_, info] : m_sprites) {
            info->onUpdate(delta);
            // Deliver finished-animation signals for every instance, so queues don't grow for sprites nobody listens to.
            // Slots must not create or destroy sprite instances: that would invalidate this loop.
            for (auto& instance : info->m_instances)
                instance->onAnimationFinished.process();
        }
    }

    sprite_instance* animated_sprites::createSpriteInstance(std::string_view name)
    {
        auto it = m_sprites.find(std::string{ name });
        if(it == m_sprites.end()) {
            log_throw("Animated Sprites Renderer createSpriteInstance: No sprite with name '{}'", name);
        }
        return it->second->createInstance();
    }

    void sprite_instance::onRender() const
    {
        m_info->m_vto.draw(0, 4, m_info->m_vto_offset + m_current_animation_it->second.start_vertex_index + m_current_frame * 4);
    }

    void sprite_info::onRender(tr::shader_ptr m_shader) const
    {
        if(m_instances.empty()) {
            return;
        }
        
        m_vto.bind();
        m_texture->bind();
        m_shader->setUniform(m_texture_id, m_texture);
        m_shader->setUniform(m_foot_id, m_foot, sizeof(float));
        for (const auto& instance : m_instances) {
            if (!instance->m_visible)
                continue;
            m_shader->setUniform(m_pos_offset_id, instance->getPosition(), sizeof(glm::vec2));
            glm::vec4 color_f = glm::vec4(instance->getColor()) / 255.0f;
            m_shader->setUniform(m_color_id, color_f, sizeof(glm::vec4));
            m_shader->setUniform(m_lean_id, instance->m_lean, sizeof(float));
            
            instance->onRender();
        }
    }

    void animated_sprites::onRender() const
    {
        m_shader->apply();
        if (m_update_matrix) {
            m_update_matrix = false;
            m_shader->setUniform(m_shader->getUniformId("uProjection"), m_projection, sizeof(glm::mat4));
            m_shader->setUniform(m_shader->getUniformId("uView"), m_view, sizeof(glm::mat4));
        }
        for (auto& [_, info] : m_sprites)
            info->onRender(m_shader);
    }

}
