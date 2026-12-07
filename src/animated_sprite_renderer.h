#pragma once

#include <nlohmann/json.hpp>

#include "tr/tr_shader.h"
#include "tr/tr_texture.h"
#include "tr/tr_vertex.h"
#include "signal_queue.h"

class image;

namespace renderer {

    class sprite_instance;
    using sprite_inst_ptr = std::unique_ptr<sprite_instance>;

    class sprite_info
    {
    public:
        struct sprite_drawable
        {
            // Number of frames in the animation is determined by the size of texcoords vector.
            /// Duration of frame in seconds
            float frame_duration;
            /// Texture coordinates for each frame
            std::vector<glm::vec4> texcoords;
            /// Width of the sprite frames
            float width;
            /// Height of the sprite frames
            float height;
            /// @brief Render origin offset X.
            /// i.e the point around which to rotate/scale the sprite. And the point which m_position refers to.
            /// The coordinates are relative to the sprite's top-left corner.
            float ox{ 0 };
            /// @brief Render origin offset Y.
            /// i.e the point around which to rotate/scale the sprite. And the point which m_position refers to.
            /// The coordinates are relative to the sprite's top-left corner.
            float oy{ 0 };
            /// @brief Start vertex index in the vertex buffer for this animation.
            std::size_t start_vertex_index{ 0 };
            /// @brief Whether the animation should loop.
            bool m_loop{ false };
        };
        struct vertex_data {
            glm::vec2 pos;
            glm::vec2 tex;
        };
        struct instance_data {
            glm::vec2 offset;
            glm::u8vec4 color;
        };

        explicit sprite_info(float ox, float oy, const glm::vec2& scale, const glm::vec2& advance, tr::texture_object_ptr texture, const nlohmann::json& j);
        ~sprite_info() = default;

        void addAnimation(const std::string& name, const sprite_drawable& drawable)
        {
            m_animations[name] = drawable;
            m_data_dirty = true;
        }

        glm::vec2 getAdvance() const { return m_advance * m_scale; }

        void setTexture(const tr::texture_object_ptr& texture) { m_texture = texture; }
        sprite_instance* createInstance();
        void onUpdate(float delta);
        void onRender(tr::shader_ptr m_shader) const;
    private:
        friend class sprite_instance;
        friend class animated_sprites;

        void build_vto();
        void build_vertices();

        // Internal data and methods for sprite info
        /// @brief Vertex object for rendering the sprites.
        tr::vertex_object m_vto;
        /// @brief List of animations that we are holding and information to draw them.
        std::map<std::string, sprite_drawable> m_animations;
        // XXX should we have a default animation? So that after a non-looping animation ends we can revert to it?
        /// @brief Scale factor for the sprite.
        glm::vec2 m_scale{ 1.0f, 1.0f };
        /// @brief Advance amount for the sprite (for positioning next sprite).
        /// Needs to be multiplied by scale when used.
        glm::vec2 m_advance{ 0.0f, 0.0f };
        /// @brief Texture object for the sprite.
        tr::texture_object_ptr m_texture;
        /// @brief Texture id
        std::any m_texture_id;
        /// @brief Uniform id for position offset.
        std::any m_pos_offset_id;
        /// @brief Uniform id for color.
        std::any m_color_id;
        /// @brief Uniform ids for the lean and the line it pivots on (the bottom of the frames).
        std::any m_lean_id;
        std::any m_foot_id;
        float m_foot{ 0.0f };
        /// @brief Offset into the vertex buffer object for this sprite's vertices.
        std::size_t m_vto_offset{ 0 };
        /// @brief Instances of sprites using this sprite info.
        std::vector<sprite_inst_ptr> m_instances;
        /// @brief Whether the vertex and instance data needs to be rebuilt.
        bool m_data_dirty{ true };
        /// @brief Shared time accumulator for synchronized animations across all instances.
        float m_shared_time_acc{ 0.0f };
    };

    class sprite_instance
    {
    public:
        sprite_instance(sprite_info& info) : m_info(&info), m_current_animation_it(m_info->m_animations.cbegin()) {}
        ~sprite_instance() = default;
        void updateInstance(const glm::vec2& position, const glm::u8vec4& color) {
            setPosition(position);
            setColor(color);
        }
        void setPosition(const glm::vec2& pos) { m_position = pos; m_instance_updated = true; }
        const glm::vec2& getPosition() const { return m_position; }
        void setColor(const glm::u8vec4& color) { m_color = color; m_instance_updated = true; }
        const glm::u8vec4& getColor() const { return m_color; }
        void setVisible(bool visible) { m_visible = visible; }
        /// Shear the top sideways against the feet, in pixels per pixel of height.
        void setLean(float lean) { m_lean = lean; }
        void setAnimation(const std::string& name);
        void resetAnimation();
        void onRender() const;
        void onUpdate(float delta);
        
        /// @brief Signal emitted when a non-looping animation finishes playing.
        /// @param animation_name The name of the animation that finished.
        core::SignalQueue<std::string> onAnimationFinished;
    private:
        friend class sprite_info;
        // Reference to the sprite information that this instance is using.
        sprite_info* m_info{ nullptr };
        /// @brief Position (top-left) of the sprite.
        glm::vec2 m_position{ 0.0f, 0.0f };
        /// @brief Color tint of the sprite.
        glm::u8vec4 m_color{ 255, 255, 255, 255 };
        /// @brief Iterator to the current animation.
        std::map<std::string, sprite_info::sprite_drawable>::const_iterator m_current_animation_it;
        /// @brief Flag to indicate if instance data needs updating.
        bool m_instance_updated{ false };
        bool m_visible{ true };
        float m_lean{ 0.0f };
        /// @brief Current frame in the animation.
        std::size_t m_current_frame{ 0 };
        /// @brief Whether the animation is playing.
        bool m_playing{ false };
        /// @brief Shared-clock time at which the current animation was started.
        float m_anim_start_time{ 0.0f };
    };

    class animated_sprites
    {
    public:
        animated_sprites();
        ~animated_sprites() = default;

        /// @brief Create a new sprite based on the provided JSON configuration.
        void createSprite(std::string_view name, const nlohmann::json& j);
        /// @brief Create a one-frame sprite from a generated image, centred on its position plus `origin`.
        void createSprite(std::string_view name, const image& picture, glm::vec2 origin);
        bool hasSprite(std::string_view name) const { return m_sprites.contains(std::string(name)); }
        /// @brief Create an instance of a sprite given a sprite index.
        // @param name Name of the sprite to create an instance of.
        /// @return A non-owning pointer to the created sprite instance.
        sprite_instance* createSpriteInstance(std::string_view name);
        void destroyInstance(sprite_instance* instance);

        void onUpdate(float delta);
        /// @brief Render all animated sprites.
        void onRender() const;

        void setProjection(const glm::mat4& proj)
        {
            if (m_projection != proj) {
                m_projection = proj;
                m_update_matrix = true;
            }
        }
        void setView(const glm::mat4& view)
        {
            if (m_view != view) {
                m_view = view;
                m_update_matrix = true;
            }
        }
    private:
        void addSprite(std::string_view name, const nlohmann::json& j, tr::texture_object_ptr texture, const std::string& texture_uniform_name);
        /// @brief Map of sprite information by name.
        std::map<std::string, std::unique_ptr<sprite_info>> m_sprites;
        /// @brief Projection matrix for rendering.
        glm::mat4 m_projection{ 1.0f };
        /// @brief View matrix for rendering.
        glm::mat4 m_view{ 1.0f };
        /// @brief Shader program for rendering animated sprites.
        tr::shader_ptr m_shader;
        /// @brief Flag to indicate if the combined matrix needs updating.
        mutable bool m_update_matrix{ true };
    };

}
// For slicing spritesheets here are some useful parameters:
// * horizontal frames
// * vertical frames
// * width / height
// * seperation x/y
// * offset x/y