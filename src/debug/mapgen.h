#pragma once

#include <memory>

#include <imgui_node_editor.h>
#include <glm/glm.hpp>
#include <vector>
#include <string>
#include <optional>

#include "tr/tr_framebuffer.h"

#include "rl/rl_map.h"
#include "map_render.h"

namespace debug {

    class mapgen
    {
    public:
        mapgen();
        ~mapgen() { ax::NodeEditor::DestroyEditor(m_context); }
        void init();
        void onRender();
        void onUpdate(float delta);
        constexpr bool shown() const { return m_shown; }
        void setShown(bool show = true) { m_shown = show; }
    private:
        glm::mat4 calcViewMatrix(const glm::vec4& content_rect);
        glm::vec3 mapToScreenCoords(const rl::map_location& loc);

        enum class NodeType { Start, Technique, Output };

        struct TechniqueConfig {
            std::string algorithm{"voronoi"};
            // voronoi
            int border{4};
            float point_scale{0.1f};
            int points{2};
            int relaxations{2};
            bool stamp{true};
            int stamp_radius{3};
            int stamp_count{1};
            // singles
            int threshold{6};
            // connect_areas
            int connect_border{4};
            // cellular_noise
            float frequency{0.03f};
            float jitter{1.0f};
            float noise_threshold{0.0f};
            std::string distance{"euclidean"};
            bool use_gradient{false};
            float gradient_low{-0.3f};
            float gradient_high{0.3f};
            // random_walk
            float walk_scale{20.0f};
            float walk_length_scale{100.0f};
            int rw_border{1};
            // random
            float live_cells{0.5f};
            int random_border{1};
            // rooms (boxes)
            int rooms_border{1};
            int room_count{12};
            int min_room_w{4};
            int max_room_w{12};
            int min_room_h{4};
            int max_room_h{12};
            std::string rooms_connection_mode{"sequential"};
            float rooms_loop_chance{0.15f};
            float rooms_shape_chance{0.0f};
            // bsp rooms
            int bsp_border{1};
            int bsp_min_leaf{16};
            int bsp_max_leaf{64};
            int bsp_room_inset{1};
            std::string bsp_connection_mode{"sequential"};
            float bsp_loop_chance{0.15f};
            float bsp_shape_chance{0.0f};
            // cellular (automata)
            int ca_border{1};
            int threshold_lo{3};
            int threshold_hi{6};
            int iterations{15};
            bool connected_areas{false};
        };

        struct Node {
            ax::NodeEditor::NodeId id{};
            ax::NodeEditor::PinId  inPin{};
            ax::NodeEditor::PinId  outPin{};
            NodeType type{NodeType::Technique};
            TechniqueConfig tech{};
            std::string label;
        };

        struct LinkInfo
        {
            ax::NodeEditor::LinkId id;
            ax::NodeEditor::PinId  input_id;
            ax::NodeEditor::PinId  output_id;
        };

        // Node editor state
        std::vector<Node> m_nodes;
        std::vector<LinkInfo> m_links;
        int m_next_unique_id{ 1 };
        ax::NodeEditor::NodeId m_selected_node{ };
        // helpers
        Node* findNodeByPin(ax::NodeEditor::PinId pin);
        Node* findNode(ax::NodeEditor::NodeId id);
        const Node* findNode(ax::NodeEditor::NodeId id) const;
        nlohmann::json buildFromGraph();
        nlohmann::json compileTechniquesFromGraph() const;
        void renderTechniqueSettings(Node& node);
        void saveToFile(const std::string& filename);

        bool m_shown{ false };
        ax::NodeEditor::EditorContext* m_context{ nullptr };
        std::shared_ptr<rl::dungeon_map> m_map;
        std::unique_ptr<map_render2> m_mr;
        tr::framebuffer_ptr m_scene_buffer;
        rl::map_location m_view_pos{ 0, 0 };
        // Zoom factor: 1.0 = 1:1, >1 zooms in, <1 zooms out
        float m_zoom{ 1.0f };
        // Additional pan offset in world units (pixels in map space)
        glm::vec2 m_pan_px{ 0.0f, 0.0f };

        /// Width of map in tiles.
        int m_width{ 60 };
        /// Height of the map in tiles.
        int m_height{ 60 };

        /// Useful icons
        tr::texture_atlas_ptr m_icons;
    };

} // namespace debug