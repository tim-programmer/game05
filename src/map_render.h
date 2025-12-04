#pragma once

#include "rl_map.h"
#include "tr_font.h"
#include "tr_texture.h"
#include "tr_vertex.h"
#include "tr_render.h"

class map_layer
{
public:
    map_layer(const nlohmann::json& config);
    ~map_layer() = default;
    void onRender() const;
    void onUpdate(float delta);
    void build(float scale, const rl::dungeon_map* map, const glm::vec4& area);
    void setProjection(const glm::mat4& proj) { m_projection = proj; m_update_matrix = true; }
    void setView(const glm::mat4& view) { m_view = view; m_update_matrix = true; m_dirty = true; }
    void rebuildIfDirty(float scale, const rl::dungeon_map* map, const glm::vec4& area);
    constexpr int getTileWidth() const { return m_tile_size[0]; }
    constexpr int getTileHeight() const { return m_tile_size[1]; }
private:
    glm::vec4 getTileTextureCoords(const rl::dungeon_map* map, int x, int y) const;

    std::array<int, 2> m_tile_size;

    std::array<int, 2> m_margin;
    std::array<int, 2> m_separation;

    std::array<int, 2> m_tile_cnt;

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
    bool m_update_matrix{ true };
    size_t m_vertex_count{ 0 };
    bool m_dirty{ true };
    float m_cached_scale{ 1.0f };
    float m_time{ 0.0f };
};

class map_render2
{
public:
    explicit map_render2(const std::shared_ptr<rl::dungeon_map>& map, const nlohmann::json& config);
    ~map_render2() = default;
    bool onUpdate(float delta);
    void changeMap(const std::shared_ptr<rl::dungeon_map>& map);
    void onRender() const;
    // set projection and modelview matrices
    void setProjection(const glm::mat4& proj);
    void setView(const glm::mat4& view);
    constexpr float getTileWidth() const { return m_width * m_scale; }
    constexpr float getTileHeight() const { return m_height * m_scale; }
    void build();
private:
    /// @brief Width of a single tile in world units.
    int m_width{ 0 };
    /// @brief Height of a single tile in world units.
    int m_height{ 0 };
    std::shared_ptr<rl::dungeon_map> m_map;
    std::vector<std::unique_ptr<map_layer>> m_layers;
    float m_scale{ 1.0f };
    // XXX store textures here and a vertex buffer for everything with same texture?
};