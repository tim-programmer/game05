#include <algorithm>
#include <set>
#include <spdlog/spdlog.h>

#include "application.h"
#include "map_render.h"
#include "core_util.h"

#include "lines.h"

namespace {
    struct vertex_data 
    {
        glm::vec2 pos;
        glm::vec2 tex;
        glm::u8vec4 color;
    };

    const char* const vertex_shader_src = R"(
        #version 330 core
        layout(location = 0) in vec2 aPosition;         // Per-vertex position
        layout(location = 1) in vec2 aTexcoord;         // Per-vertex texture coordinate  
        layout(location = 2) in vec4 aColor;            // Per-vertex color
        uniform mat4 uProjection;
        uniform mat4 uView;
        out vec2 vTexcoord;
        out vec4 vColor;
        void main() {
            vTexcoord = aTexcoord;
            vColor = aColor;
            gl_Position = uProjection * uView * vec4(aPosition, 0.0, 1.0);
        })";

    const char* const fragment_shader_src = R"(
        #version 330 core
        in vec2 vTexcoord;
        in vec4 vColor;
        out vec4 FragColor;
        uniform sampler2D uTexture;
        uniform float uTime;
        
        // Simple noise function for flickering
        float hash(vec2 p) {
            return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
        }
        
        float noise(vec2 p) {
            vec2 i = floor(p);
            vec2 f = fract(p);
            f = f * f * (3.0 - 2.0 * f);
            float a = hash(i);
            float b = hash(i + vec2(1.0, 0.0));
            float c = hash(i + vec2(0.0, 1.0));
            float d = hash(i + vec2(1.0, 1.0));
            return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
        }
        
        void main() {
            // Create flickering based on time and position
            float flicker = noise(vTexcoord * 10.0 + uTime * 2.0) * 0.15 + 0.85;
            
            // Add color variation for torch effect (orange/yellow tints)
            float colorShift = noise(vTexcoord * 8.0 + uTime * 1.5) * 0.5 + 0.5;
            vec3 torchTint = mix(vec3(1.0, 0.6, 0.2), vec3(1.0, 0.9, 0.4), colorShift);
            
            // Apply flicker to lit areas only (where vColor is brighter)
            float brightness = (vColor.r + vColor.g + vColor.b) / 3.0;
            float flickerAmount = brightness * (flicker - 1.0) + 1.0;
            
            // Blend torch tint based on brightness
            vec3 finalTint = mix(vec3(1.0), torchTint, brightness * 0.3);
            
            vec4 texColor = texture(uTexture, vTexcoord);
            FragColor = texColor * vColor * flickerAmount * vec4(finalTint, 1.0);
        })";

    const uint8_t wang_4x12_tile_bits[47] = {
        0b00010000, 0b00010100, 0b01010100, 0b01010000, 0b10010100, 0b01011100, 0b01110100,
        0b01010010, 0b00011100, 0b01111101, 0b01111100, 0b01110000, 0b00010001, 0b00010101, 
        0b01010101, 0b01010001, 0b00011101, 0b01111111, 0b11111101, 0b01110001, 0b00011111, 
        0b01110111, 0b11110101, 0b00010001, 0b00000101, 0b01000101, 0b01000001, 0b00010111, 
        0b11011111, 0b11110111, 0b11010001, 0b01011111, 0b11111111, 0b11011101, 0b11110001, 
        0b11111111, 0b00000100, 0b01000100, 0b01000000, 0b00100101, 0b01000111, 0b11000101, 
        0b01001001, 0b00000111, 0b11000111, 0b11010111, 0b11000001,
    };

    int GetAttribute(const tr::shader_ptr& m_shader, const std::string& name, const nlohmann::json& config, int default_value)
    {
        if(config.contains(name)) {
            if(config[name].is_number_integer()) {
                return config[name].get<int>();
            } else if(config[name].is_string()) {
                return m_shader->getAttributeLocation(config[name].get<std::string>());
            } else {
                log_throw("invalid attribute '{}' in map layer config", name);
            }
        }
        return default_value;
    }
    
    // Sample visibility at a tile corner by averaging adjacent tiles
    float sampleVisibilityAtCorner(const rl::dungeon_map* map, int cx, int cy, int map_w, int map_h)
    {
        // Average visibility of the 4 tiles that share this corner
        float total = 0.0f;
        int count = 0;
        
        for(int dy = -1; dy <= 0; ++dy) {
            for(int dx = -1; dx <= 0; ++dx) {
                int tx = cx + dx;
                int ty = cy + dy;
                if(tx >= 0 && tx < map_w && ty >= 0 && ty < map_h) {
                    total += map->visibility(tx, ty);
                    count++;
                }
            }
        }
        
        return count > 0 ? (total / count) : 0.0f;
    }
}


// bool map_render::onUpdate(double delta)
// {
//     bool update_needed{ false };
//     static float acc_time{ 0.0f };

//     acc_time += static_cast<float>(delta);

//     for(auto [tile_x, tile_y, tile] : m_map) {
//         auto& renderinfo = m_map.getRenderInfo({ tile_x, tile_y });
//         if(renderinfo.flash_duration > 0.0f) {
//             float t = std::fmod(acc_time, renderinfo.flash_duration) / renderinfo.flash_duration;
//             if(t > 0.5f) {
//                 t = 1.0f - t;
//             }
//             t *= 2.0f;
//             renderinfo.color.r = static_cast<uint8_t>(renderinfo.start_color.r * (1.0f - t) + renderinfo.end_color.r * t);
//             renderinfo.color.g = static_cast<uint8_t>(renderinfo.start_color.g * (1.0f - t) + renderinfo.end_color.g * t);
//             renderinfo.color.b = static_cast<uint8_t>(renderinfo.start_color.b * (1.0f - t) + renderinfo.end_color.b * t);
//             renderinfo.color.a = static_cast<uint8_t>(renderinfo.start_color.a * (1.0f - t) + renderinfo.end_color.a * t);

//             // spdlog::debug("{},{} {} {} {}", tile_x, tile_y, renderinfo.start_color.r, renderinfo.end_color.r, renderinfo.color.r);
//             // spdlog::debug("Flash at {},{} t={} color={},{},{},{}", tile_x, tile_y, t, renderinfo.color.r, renderinfo.color.g, renderinfo.color.b, renderinfo.color.a);

//             update_needed = true;
//         }
//     }
//     return update_needed;
// }

map_render2::map_render2(const std::shared_ptr<rl::dungeon_map>& map, const nlohmann::json& config)
    : m_map(map)
{
    if(config.contains("scale")) {
        m_scale = config["scale"].get<float>();
    }

    // tile_width is the base tile unit before scaling that we use to convert from map co-ords to screen co-ords.
    if(config.contains("tile_width")) {
        m_width = config["tile_width"].get<int>();
    } else {
        log_throw("no tile_width in map config");
    }

    // tile_heighht is the base tile unit before scaling that we use to convert from map co-ords to screen co-ords.
    if(config.contains("tile_height")) {
        m_height = config["tile_height"].get<int>();
    } else {
        log_throw("no tile_height in map config");
    }

    if(!config.contains("layers")) {
        log_throw("no layers in map config");
    }

    for(const auto& layer_json : config["layers"]) {
        m_layers.emplace_back(std::make_unique<map_layer>(layer_json));
    }

    // Build layers
    build();
}

void map_render2::build()
{
    // XXX get area from content size for map. or pass in as a parameter.
    glm::vec4 map_area{ 0 };
    for(auto& layer : m_layers) {
        layer->build(m_scale, m_map.get(), map_area);
    }
}

bool map_render2::onUpdate(float delta)
{
    (void) delta;
    glm::vec4 map_area{ 0 };
    for(const auto& layer : m_layers) {
        layer->rebuildIfDirty(m_scale, m_map.get(), map_area);
        layer->onUpdate(delta);
    }
    return false;
}

void map_render2::changeMap(const std::shared_ptr<rl::dungeon_map>& map)
{
    m_map = map;
}

void map_render2::onRender() const
{
    for(const auto& layer : m_layers) {
        layer->onRender();
    }
}

void map_render2::setProjection(const glm::mat4& proj)
{
    for(auto& layer : m_layers) {
        layer->setProjection(proj);
    }
}

void map_render2::setView(const glm::mat4& view)
{
    for(auto& layer : m_layers) {
        layer->setView(view);
    }
}

map_layer::map_layer(const nlohmann::json& config)
    : m_vto(core::application::get().getGraphics().createVertexObject())
{
    
    for(const auto& [name, _] : config.items()) {
        spdlog::debug("key {}", name);
    }

    // XXX could add tiled tsx file support here.
    if(!config.contains("texture")) {
        log_throw("no texture in map layer config");
    }
    if(!config.contains("region_size")) {
        log_throw("no region_size in map layer config");
    }
    if(!config.contains("clusters")) {
        log_throw("No cluster definitions found.");
    }

    auto& gfx = core::application::get().getGraphics();
    m_texture = gfx.createTextureFromJson(config["texture"]);

    m_tile_size = config["region_size"];

    // image img;
    // lines line;
    // line.setThickness(1)
    //     .setPerturbationChance(0.2)
    //     .setBorder(3, 3)
    //     .setAmplitude(0)
    //     .genTiles(img, m_tile_size[0], m_tile_size[1]);
    // m_texture = gfx.createTextureFromMemory(img.getData(), img.getWidth(), img.getHeight(), 4, tr::data_format::UINT8);

    if(config.contains("margin")) {
        auto offset = config["margin"];
        if(offset.is_array() && offset.size() == 2) {
            m_margin = offset;
        } else if(offset.is_number_integer()) {
            m_margin[0] = m_margin[1] = offset.get<int>();
        } else {
            log_throw("invalid offset in map layer config");
        }
    }

    if(config.contains("separation")) {
        auto separation = config["separation"];
        if(separation.is_array() && separation.size() == 2) {
            m_separation = separation;
        } else if(separation.is_number_integer()) {
            m_separation[0] = m_separation[1] = separation.get<int>();
        } else {
            log_throw("invalid separation in map layer config");
        }
    }

    // Calculate number of tiles in texture.
    m_tile_cnt[0] = (m_texture->width<int>() - m_margin[0]) / (m_tile_size[0] + m_separation[0]);
    m_tile_cnt[1] = (m_texture->height<int>() - m_margin[1]) / (m_tile_size[1] + m_separation[1]);

    if(config.contains("zorder")) {
        m_zorder = config["zorder"].get<int>();
    }

    // Resize the tile mapping to account for the number of tiles defined.
    m_tile_mapping.resize(static_cast<size_t>(rl::tile_type::MAX));

    // XXX we should do another definition that let's us define groups of clusters
    // e.g. we have floor tiles of { "floor": [ "floor1", "floor2", "floor3" ] }
    // then we randomly select which tile to use for the layer.
    // n.b. we definitely would not want to randomly change tiles every render or update!
    for(const auto& [name, coords] : config["clusters"].items()) {
        if(!coords.is_array() || coords.size() < 2) {
            log_throw("Expected co-ordinates in cluster definition to be and array ({}) of size at least 2 ({})", 
                coords.type_name(), 
                coords.size());
        }
        std::array<int, 4> new_coord{ coords[0], coords[1], m_tile_size[0], m_tile_size[1] };
        if(coords.size() >= 3) {
            new_coord[3] = new_coord[2] = coords[2];
        }
        if(coords.size() >= 4) {
            new_coord[3] = coords[3];
        }
        m_clusters[name] = new_coord;
        
        m_tile_mapping[static_cast<size_t>(rl::GetTileTypeByName(name))] = new_coord;
    }

    int pos_attr = 0;
    int tex_attr = 1;
    int col_inst_attr = 2;
    if(config.contains("shader")) {
        if(config["shader"].is_string()) {
            m_shader = gfx.getShader(config["shader"].get<std::string>());
        } else if(config["shader"].is_object()) {
            m_shader = gfx.createShader(config["shader"]["name"].get<std::string>(), config["shader"]);
        }
    }
    if(!m_shader) {
        // Fall back to a default shader
        std::vector<std::map<std::string, std::string>> shader_list;
        std::map<std::string, std::string> vs;
        vs["type"] = "vertex";
        vs["shader"] = vertex_shader_src;
        std::map<std::string, std::string> fs;
        fs["type"] = "fragment";
        fs["shader"] = fragment_shader_src;
        shader_list.emplace_back(vs);
        shader_list.emplace_back(fs);
        m_shader = gfx.createShader("map_render_shader", shader_list);
    }
    // abstract attribute locations
    pos_attr = GetAttribute(m_shader, "position", config, 0);
    tex_attr = GetAttribute(m_shader, "tex_coord", config, 1);
    col_inst_attr = GetAttribute(m_shader, "color", config, 2);

    // XXX abstract texture uniform
    m_shader->apply();
    m_shader->setUniform(m_shader->getUniformId("uTexture"), 0, sizeof(int));

    // Create vertex buffers here.
    // Setup vertex object
    // XXX if we have a json we should pass it to createVertexObject()
    tr::vertex_format_list_t vertex_fmt{
        // attribute X is the position
        tr::vertex_format{ "pos", pos_attr, 2, tr::data_format::FLOAT32, offsetof(vertex_data, pos) },
        // attribute X is the texture co-ordinates.
        tr::vertex_format{ "tex", tex_attr, 2, tr::data_format::FLOAT32, offsetof(vertex_data, tex) },
        tr::vertex_format{ "color",  col_inst_attr, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(vertex_data, color) } };
    m_vto.add<vertex_data>(vertex_fmt);

    // tr::vertex_format_list_t instance_fmt{
    //     // attribute X is the texture co-ordinates.
    //     tr::vertex_format{ "color",  col_inst_attr, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(instance_data, color) },
    // };
    // instance_fmt[0].m_divisor = 1; // advance per instance
    // m_vto.add<instance_data>(instance_fmt);

    // not indexed.
    m_vto.build(false);
    m_vto.setPrimitive(tr::primitive::triangles);
}

void map_layer::onUpdate(float delta)
{
    m_time += delta;
    
    m_shader->apply();
    m_shader->setUniform(m_shader->getUniformId("uTime"), m_time, sizeof(float));
    
    if(m_update_matrix) {
        m_shader->setUniform(m_shader->getUniformId("uProjection"),  m_projection, sizeof(glm::mat4));
        m_shader->setUniform(m_shader->getUniformId("uView"),  m_view, sizeof(glm::mat4));
        m_update_matrix = false;
    }
}

glm::vec4 map_layer::getTileTextureCoords(const rl::dungeon_map* map, int x, int y) const
{
    // Choose a safe index within atlas bounds: 0 for floor, 1 for wall (or vice versa)
    auto tile_type = map->getTileType(x, y);
    const auto& coords = m_tile_mapping[static_cast<size_t>(tile_type)];
    
    // Add small epsilon (0.5 pixels) to prevent texture bleeding at different zoom levels
    const float epsilon = 0.5f;
    const float tex_width = static_cast<float>(m_texture->width<int>());
    const float tex_height = static_cast<float>(m_texture->height<int>());
    const float epsilon_u = epsilon / tex_width;
    const float epsilon_v = epsilon / tex_height;
    
    const float tx  = static_cast<float>(coords[0]) / tex_width;
    const float ty  = static_cast<float>(coords[1]) / tex_height;
    const float tw  = static_cast<float>(coords[2]) / tex_width;
    const float th  = static_cast<float>(coords[3]) / tex_height;
    
    // Inset UV coordinates to avoid sampling adjacent tiles
    return glm::vec4(tx + epsilon_u, ty + epsilon_v, tx + tw - epsilon_u, ty + th - epsilon_v);
}

void map_layer::build(float scale, const rl::dungeon_map* map, const glm::vec4& area)
{
    (void) area;

    std::vector<vertex_data> vertices;
    // std::vector<instance_data> instances;
    m_vertex_count = 0;

    // // Calculate viewport bounds in tile coordinates from inverse view matrix
    // // Correct inverse MVP: inverse of (projection * view)
    // glm::mat4 inv_mvp = glm::inverse(m_projection * m_view);
    
    // // Transform NDC corners to world space
    // glm::vec4 corners[4] = {
    //     inv_mvp * glm::vec4(-1.0f, -1.0f, 0.0f, 1.0f),  // bottom-left
    //     inv_mvp * glm::vec4( 1.0f, -1.0f, 0.0f, 1.0f),  // bottom-right
    //     inv_mvp * glm::vec4(-1.0f,  1.0f, 0.0f, 1.0f),  // top-left
    //     inv_mvp * glm::vec4( 1.0f,  1.0f, 0.0f, 1.0f),  // top-right
    // };
    
    // // Perspective divide and find min/max world coordinates
    // float min_x = std::numeric_limits<float>::max();
    // float max_x = std::numeric_limits<float>::lowest();
    // float min_y = std::numeric_limits<float>::max();
    // float max_y = std::numeric_limits<float>::lowest();
    
    // for(auto& corner : corners) {
    //     corner /= corner.w;
    //     min_x = std::min(min_x, corner.x);
    //     max_x = std::max(max_x, corner.x);
    //     min_y = std::min(min_y, corner.y);
    //     max_y = std::max(max_y, corner.y);
    // }
    
    // // Convert to tile coordinates with 1-tile border for safety
    const float tile_width = static_cast<float>(m_tile_size[0]) * scale;
    const float tile_height = static_cast<float>(m_tile_size[1]) * scale;
    const int map_w = static_cast<int>(map->getWidth());
    const int map_h = static_cast<int>(map->getHeight());
    // const int ix0 = static_cast<int>(std::floor(min_x / tile_width)) - 1;
    // const int ix1 = static_cast<int>(std::ceil(max_x / tile_width)) + 1;
    // const int iy0 = static_cast<int>(std::floor(min_y / tile_height)) - 1;
    // const int iy1 = static_cast<int>(std::ceil(max_y / tile_height)) + 1;
    // int tile_min_x = ix0 < 0 ? 0 : ix0;
    // int tile_max_x = ix1 > (map_w - 1) ? (map_w - 1) : ix1;
    // int tile_min_y = iy0 < 0 ? 0 : iy0;
    // int tile_max_y = iy1 > (map_h - 1) ? (map_h - 1) : iy1;

    int tile_min_x = 0;
    int tile_min_y = 0;
    int tile_max_x = map_w;
    int tile_max_y = map_h;

    // Guard against inverted bounds (e.g., due to matrix or coordinate issues)
    if (tile_min_x > tile_max_x) std::swap(tile_min_x, tile_max_x);
    if (tile_min_y > tile_max_y) std::swap(tile_min_y, tile_max_y);

    // Viewport culling: iterate only visible tiles

    // Only iterate over visible tiles
    for(int tile_y = tile_min_y; tile_y <= tile_max_y; ++tile_y) {
        if(tile_y < 0 || tile_y >= map_h) continue;
        for(int tile_x = tile_min_x; tile_x <= tile_max_x; ++tile_x) {
            if(tile_x < 0 || tile_x >= map_w) continue;
            const float x0{ tile_x * tile_width };
            const float y0{ tile_y * tile_height };
            const float x1{ (tile_x + 1) * tile_width };
            const float y1{ (tile_y + 1) * tile_height };

            // Get tile visibility (for culling only)
            const float tile_visibility = map->visibility(tile_x, tile_y);
            
            // Skip never-seen tiles
            if(core::are_equal(tile_visibility, 0.0f)) {
                continue;
            }
            
            // Sample visibility at each corner for smooth interpolation
            float vis_tl = sampleVisibilityAtCorner(map, tile_x, tile_y, map_w, map_h);         // top-left
            float vis_tr = sampleVisibilityAtCorner(map, tile_x + 1, tile_y, map_w, map_h);     // top-right
            float vis_bl = sampleVisibilityAtCorner(map, tile_x, tile_y + 1, map_w, map_h);     // bottom-left
            float vis_br = sampleVisibilityAtCorner(map, tile_x + 1, tile_y + 1, map_w, map_h); // bottom-right
            
            // Convert to color values
            uint8_t c_tl = static_cast<uint8_t>(glm::clamp(vis_tl * 255.0f, 0.0f, 255.0f));
            uint8_t c_tr = static_cast<uint8_t>(glm::clamp(vis_tr * 255.0f, 0.0f, 255.0f));
            uint8_t c_bl = static_cast<uint8_t>(glm::clamp(vis_bl * 255.0f, 0.0f, 255.0f));
            uint8_t c_br = static_cast<uint8_t>(glm::clamp(vis_br * 255.0f, 0.0f, 255.0f));
            
            glm::u8vec4 color_tl{ c_tl, c_tl, c_tl, 255 };
            glm::u8vec4 color_tr{ c_tr, c_tr, c_tr, 255 };
            glm::u8vec4 color_bl{ c_bl, c_bl, c_bl, 255 };
            glm::u8vec4 color_br{ c_br, c_br, c_br, 255 };

            auto texcoords = getTileTextureCoords(map, tile_x, tile_y);
            // Triangle 1: TL, BL, BR
            vertices.emplace_back(vertex_data{ glm::vec2(x0, y0), glm::vec2(texcoords.x, texcoords.y), color_tl });
            vertices.emplace_back(vertex_data{ glm::vec2(x0, y1), glm::vec2(texcoords.x, texcoords.w), color_bl });
            vertices.emplace_back(vertex_data{ glm::vec2(x1, y1), glm::vec2(texcoords.z, texcoords.w), color_br });
            // Triangle 2: TL, BR, TR
            vertices.emplace_back(vertex_data{ glm::vec2(x0, y0), glm::vec2(texcoords.x, texcoords.y), color_tl });
            vertices.emplace_back(vertex_data{ glm::vec2(x1, y1), glm::vec2(texcoords.z, texcoords.w), color_br });
            vertices.emplace_back(vertex_data{ glm::vec2(x1, y0), glm::vec2(texcoords.z, texcoords.y), color_tr });

            // Darken based on visibility
            // color.r = static_cast<uint8_t>(color.r * visibility);
            // color.g = static_cast<uint8_t>(color.g * visibility);
            // color.b = static_cast<uint8_t>(color.b * visibility);
            // const uint8_t vis = static_cast<uint8_t>(255 * visibility);
            // glm::u8vec4 color{ vis, vis, vis, 255 };
            
            // instances.emplace_back(instance_data{ color });

            m_vertex_count += 6;
        }
    }
    
    m_vto.update<vertex_data>(0, vertices);
    // m_vto.update<instance_data>(1, instances);
    
    m_dirty = false;
    m_cached_scale = scale;
}

void map_layer::rebuildIfDirty(float scale, const rl::dungeon_map* map, const glm::vec4& area)
{
    if(m_dirty) {
        build(scale, map, area);
    }
}

void map_layer::onRender() const
{
    // Skip rendering if no vertices (e.g., when viewport is outside map bounds)
    if(m_vertex_count == 0) {
        return;
    }
    
    m_shader->apply();
    // m_shader->setUniform(m_tex_uniform_id, 0, sizeof(int));
    m_vto.bind();
    m_texture->bind();

    // Draw all vertices - instance color attribute has divisor=1 so color advances every 6 vertices (one per tile)
    m_vto.draw(0, m_vertex_count);
}