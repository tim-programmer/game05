#pragma once

#include "rl_map.h"
#include "tr_font.h"
#include "tr_texture.h"
#include "tr_vertex.h"
#include "tr_render.h"
#include "tr_framebuffer.h"

class map_layer
{
public:
    map_layer(const nlohmann::json& config, bool revealMap);
    ~map_layer() = default;
    void onRender() const;
    void build(float scale, const rl::dungeon_map* map);
    void setProjection(const glm::mat4& proj)
    {
        if (m_projection != proj) {
            m_projection = proj;
            m_dirty = true;
        }
    }
    void setView(const glm::mat4& view)
    {
        if (m_view != view) {
            m_view = view;
            m_dirty = true;
        }
    }
    void markDirty() { m_dirty = true; }
    void rebuildIfDirty(float scale, const rl::dungeon_map* map);
    constexpr int getTileWidth() const { return m_tile_size[0]; }
    constexpr int getTileHeight() const { return m_tile_size[1]; }
private:
    glm::vec4 getTileTextureCoords(const rl::dungeon_map* map, int x, int y) const;

    std::array<int, 2> m_tile_size;

    bool m_reveal_map;

    // XXX need edge/corner mapping if not wang tiles.
    int m_zorder{ 0 };

    // Mapping of cluster names to co-ordinates in the texture.
    std::map<std::string, std::array<int, 4>> m_clusters;
    // Realized array of tile_type -> co-ordinates in the texture.
    std::vector<std::array<int, 4>> m_tile_mapping;

    tr::texture_object_ptr m_texture{ nullptr };
    tr::shader_ptr m_shader{ nullptr };
    tr::vertex_object m_vto;
    /// @brief Projection matrix for rendering.
    glm::mat4 m_projection{ 1.0f };
    /// @brief View matrix for rendering.
    glm::mat4 m_view{ 1.0f };
    size_t m_vertex_count{ 0 };
    bool m_dirty{ true };
    float m_cached_scale{ 1.0f };
};

class map_render
{
public:
    explicit map_render(const std::shared_ptr<rl::dungeon_map>& map, const nlohmann::json& config, int width, int height);
    ~map_render() = default;
    bool onUpdate(float delta);
    void changeMap(const std::shared_ptr<rl::dungeon_map>& map);
    void onRender() const;
    void onResize(int width, int height);
    // set projection and modelview matrices
    void setProjection(const glm::mat4& proj);
    void setView(const glm::mat4& view);
    void markDirty();
    constexpr float getTileWidth() const { return m_tile_width * m_scale; }
    constexpr float getTileHeight() const { return m_tile_height * m_scale; }
    void build();
private:
    /// @brief Width of a single tile in world units.
    int m_tile_width{ 0 };
    /// @brief Height of a single tile in world units.
    int m_tile_height{ 0 };
    std::shared_ptr<rl::dungeon_map> m_map;
    std::vector<std::unique_ptr<map_layer>> m_layers;
    float m_scale{ 1.0f };
    // XXX store textures here and a vertex buffer for everything with same texture?
    tr::framebuffer_ptr m_fbo;
    tr::shader_ptr m_shader;
    float m_time{ 0.0f };
    /// @brief Holds the light overlay.
    tr::texture_object_ptr m_light_overlay;
};