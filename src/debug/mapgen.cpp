#include <set>

#include <imgui.h>
#include <imgui_node_editor.h>
#include <glm/gtc/type_ptr.hpp>

#include <ImGuiFileDialog.h>

#include "application.h"
#include "tr/tr_camera.h"
#include "tr/resource.h"
#include "toml.hpp"

#include "mapgen.h"
#include "debug_icons.h"

namespace ed = ax::NodeEditor;
using json = nlohmann::json;

namespace debug {

    // Helper lookups
    mapgen::Node* mapgen::findNodeByPin(ax::NodeEditor::PinId pin)
    {
        for(auto& n : m_nodes) {
            if(n.inPin == pin || n.outPin == pin) return &n;
        }
        return nullptr;
    }

    mapgen::Node* mapgen::findNode(ax::NodeEditor::NodeId id)
    {
        for(auto& n : m_nodes) {
            if(n.id == id) return &n;
        }
        return nullptr;
    }

    const mapgen::Node* mapgen::findNode(ax::NodeEditor::NodeId id) const
    {
        for(auto const& n : m_nodes) {
            if(n.id == id) return &n;
        }
        return nullptr;
    }

    void mapgen::saveToFile(const std::string& filename)
    {
        if(filename.contains(".json")) {
            // save as json
            json cfg;
            cfg["width"] = m_width;
            cfg["height"] = m_height;
            cfg["techniques"] = compileTechniquesFromGraph();
            tr::resource::save(filename, cfg.dump(2));
        } else {
            // Save as toml
            toml::value tbl;
            tbl["width"] = toml::value(m_width);
            tbl["height"] = toml::value(m_height);

            // Build techniques array as an array of tables
            toml::array techs;
            json jtechs = compileTechniquesFromGraph();
            if(jtechs.is_array()) {
                for(const auto& jt : jtechs) {
                    toml::table t;
                    for(auto it = jt.begin(); it != jt.end(); ++it) {
                        const std::string key = it.key();
                        const auto& val = it.value();
                        if(val.is_boolean()) {
                            t[key] = toml::value(val.get<bool>());
                        } else if(val.is_number_float()) {
                            t[key] = toml::value(val.get<double>());
                        } else if(val.is_number_integer()) {
                            t[key] = toml::value(static_cast<int64_t>(val.get<int64_t>()));
                        } else if(val.is_string()) {
                            t[key] = toml::value(val.get<std::string>());
                        }
                        // Note: current techniques only use primitive fields
                    }
                    techs.push_back(toml::value(std::move(t)));
                }
            }
            tbl["techniques"] = toml::value(std::move(techs));

            tr::resource::save(filename, toml::format(tbl));
        }
    }

    json mapgen::compileTechniquesFromGraph() const
    {
        // Find Start and Output
        auto findLinkFrom = [&](ax::NodeEditor::PinId out){
            for(auto const& l : m_links) {
                if(l.output_id == out) return std::optional<ax::NodeEditor::PinId>(l.input_id);
            }
            return std::optional<ax::NodeEditor::PinId>{}; };
        const Node* start = nullptr;
        for(auto const& n : m_nodes) { if(n.type==NodeType::Start) start=&n; }
        json techniques = json::array();
        if(!start) return techniques; // empty
        // Traverse linearly Start -> ... -> Output collecting technique nodes
        auto curPin = start->outPin;
        std::vector<ax::NodeEditor::NodeId> visited;
        while(true) {
            auto nextIn = findLinkFrom(curPin);
            if(!nextIn) break;
            // Find node owning input pin
            const Node* target = nullptr;
            for(auto const& n : m_nodes) if(n.inPin == *nextIn) { target = &n; break; }
            if(!target) break;
            if(std::find(visited.begin(), visited.end(), target->id) != visited.end()) break;
            visited.push_back(target->id);
            if(target->type == NodeType::Technique) {
                json t;
                t["algorithm"] = target->tech.algorithm;
                if(target->tech.algorithm == "voronoi") {
                    t["border"] = target->tech.border;
                    t["point_scale"] = target->tech.point_scale;
                    t["points"] = target->tech.points;
                    t["relaxations"] = target->tech.relaxations;
                    t["stamp"] = target->tech.stamp;
                    t["stamp_radius"] = target->tech.stamp_radius;
                    t["stamp_count"] = target->tech.stamp_count;
                } else if(target->tech.algorithm == "singles") {
                    t["border"] = target->tech.border;
                    t["threshold"] = target->tech.threshold;
                } else if(target->tech.algorithm == "connect_areas") {
                    t["border"] = target->tech.connect_border;
                } else if(target->tech.algorithm == "cellular_noise") {
                    t["border"] = target->tech.border;
                    t["frequency"] = target->tech.frequency;
                    t["jitter"] = target->tech.jitter;
                    t["threshold"] = target->tech.noise_threshold;
                    t["distance"] = target->tech.distance;
                    t["use_gradient"] = target->tech.use_gradient;
                    t["gradient_low"] = target->tech.gradient_low;
                    t["gradient_high"] = target->tech.gradient_high;
                } else if(target->tech.algorithm == "random_walk") {
                    t["border"] = target->tech.rw_border;
                    t["walk_scale"] = target->tech.walk_scale;
                    t["walk_length_scale"] = target->tech.walk_length_scale;
                } else if(target->tech.algorithm == "random") {
                    t["border"] = target->tech.random_border;
                    t["live_cells"] = target->tech.live_cells;
                } else if(target->tech.algorithm == "cellular") {
                    t["border"] = target->tech.ca_border;
                    t["threshold_lo"] = target->tech.threshold_lo;
                    t["threshold_hi"] = target->tech.threshold_hi;
                    t["iterations"] = target->tech.iterations;
                    t["connected_areas"] = target->tech.connected_areas;
                } else if(target->tech.algorithm == "rooms") {
                    t["border"] = target->tech.rooms_border;
                    t["room_count"] = target->tech.room_count;
                    t["min_width"] = target->tech.min_room_w;
                    t["max_width"] = target->tech.max_room_w;
                    t["min_height"] = target->tech.min_room_h;
                    t["max_height"] = target->tech.max_room_h;
                    t["connection_mode"] = target->tech.rooms_connection_mode;
                    t["loop_chance"] = target->tech.rooms_loop_chance;
                    t["shape_chance"] = target->tech.rooms_shape_chance;
                } else if(target->tech.algorithm == "bsp") {
                    t["border"] = target->tech.bsp_border;
                    t["min_leaf"] = target->tech.bsp_min_leaf;
                    t["max_leaf"] = target->tech.bsp_max_leaf;
                    t["room_inset"] = target->tech.bsp_room_inset;
                    t["connection_mode"] = target->tech.bsp_connection_mode;
                    t["loop_chance"] = target->tech.bsp_loop_chance;
                    t["shape_chance"] = target->tech.bsp_shape_chance;
                }
                techniques.push_back(t);
            } else if(target->type == NodeType::Output) {
                break;
            }
            curPin = target->outPin;
        }
        return techniques;
    }

    json mapgen::buildFromGraph()
    {
        json cfg;
        cfg["width"] = m_width;
        cfg["height"] = m_height;
        cfg["techniques"] = compileTechniquesFromGraph();
        if(cfg["techniques"].is_array() && !cfg["techniques"].empty()) {
            try {
                m_map->generate(cfg);
            } catch(std::exception& e) {
                // error already logged to spdlog.
                if(ImGui::BeginPopupModal("GenerateException")) {
                    ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Encountered an error generating map");
                    ImGui::Text(e.what());
                    ImGui::EndPopup();
                }
            }
            m_mr->build();
        }
        return cfg;
    }

    void IntSliderWithArrows(const std::string& label, int vmin, int vmax, int& value)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();

        ImGui::Text(label.c_str());
        ImGui::TableNextColumn();

        std::string sliderx_label{ fmt::format("##{}", label) };
        std::string leftx_arrow_label{ fmt::format("##{}Left", label) };
        if(ImGui::ArrowButton(leftx_arrow_label.c_str(), ImGuiDir::ImGuiDir_Left)) {
            if(--value <= vmin) {
                value = vmin;
            }
        }
        ImGui::SameLine();
        ImGui::SliderInt(sliderx_label.c_str(), &value, vmin, vmax);
        ImGui::SameLine();
        std::string rightx_arrow_label = fmt::format("##{}Right", label);
        if(ImGui::ArrowButton(rightx_arrow_label.c_str(), ImGuiDir::ImGuiDir_Right)) {
            if(++value >= vmax) {
                value = vmax;
            }
        }
    }

    mapgen::mapgen()
        : m_scene_buffer(std::make_unique<tr::framebuffer>(core::application::get().getGraphics().createFramebuffer(512, 512)))
        , m_icons(GetDebugIconTextureAtlas())
    {
        m_scene_buffer->setClearColor(0.3f, 0.3f, 0.3f, 1.0f);
        m_scene_buffer->setBufferClear(tr::buffer_bits::color | tr::buffer_bits::depth);
        m_scene_buffer->enableDepthTest(true);
    }

    void mapgen::init() 
    {
        m_map = std::make_shared<rl::dungeon_map>();
        m_map->generateArena(10, 10);

        json mr_config{ 
            { "tile_width", 16 },
            { "tile_height", 16 },
            { "scale", 1.0 },
            { "layers", { { { "texture", "textures/RA_Caverns.png" }, { "region_size", { 16, 16 } }, { "clusters", { { "wall", { 64, 128 } }, { "floor", { 144, 16 } } } } } } },
        };
        m_mr = std::make_unique<map_render2>(m_map, mr_config);

        ed::Config config;
        m_context = ed::CreateEditor(&config);

        // Seed graph with Start and Output nodes
        Node start; 
        start.id = ed::NodeId(m_next_unique_id++); 
        start.outPin = ed::PinId(m_next_unique_id++); 
        start.type = NodeType::Start; 
        start.label = "Start";
        Node out; 
        out.id = ed::NodeId(m_next_unique_id++); 
        out.inPin = ed::PinId(m_next_unique_id++); 
        out.type = NodeType::Output; 
        out.label = "Output";
        m_nodes.push_back(start);
        m_nodes.push_back(out);
    }

    glm::vec3 mapgen::mapToScreenCoords(const rl::map_location& loc)
    {
        glm::vec3 screen_pos;

        // Need to know how big each map tile is in screen space.
        const float tile_width = m_mr->getTileWidth();
        const float tile_height = m_mr->getTileHeight();

        // screen_pos.x = (loc.x + 0.5f) * tile_width;
        // screen_pos.y = (loc.y + 0.5f) * tile_height;
        screen_pos.x = (loc.x) * tile_width;
        screen_pos.y = (loc.y) * tile_height;
        screen_pos.z = 0.f;

        return screen_pos;
    }

    glm::mat4 mapgen::calcViewMatrix(const glm::vec4& content_rect)
    {
        glm::vec3 screen_pos{ mapToScreenCoords(m_view_pos) };
        // Apply additional pan in world units
        screen_pos.x += m_pan_px.x;
        screen_pos.y += m_pan_px.y;

        const float map_width_px = m_map->getWidth() * m_mr->getTileWidth();
        const float map_height_px = m_map->getHeight() * m_mr->getTileHeight();
        const float content_width = content_rect.z - content_rect.x;
        const float content_height = content_rect.w - content_rect.y;

        if(map_width_px < content_width) {
            // Map is smaller than content rect width, center it.
            screen_pos.x = (map_width_px - content_width) / 2.0f;
        } else {
            const float map_w = map_width_px - content_width;
            screen_pos.x = glm::clamp(screen_pos.x - content_width / 2.0f, content_rect.x, map_w);
        }
        if(map_height_px < content_height) {
            // Map is smaller than content rect height, center it.
            screen_pos.y = (map_height_px - content_height) / 2.0f;
        } else {
            const float map_h = map_height_px - content_height;
            screen_pos.y = glm::clamp(screen_pos.y - content_height / 2.0f, content_rect.y, map_h);
        }
        // m_map_offset = screen_pos;
        return glm::translate(glm::mat4(1.0f), -screen_pos);
    }

    void mapgen::renderTechniqueSettings(Node& n)
    {
        // Algorithm selector
        const char* algos[] = {
            "voronoi",
            "singles",
            "connect_areas",
            "cellular_noise",
            "random_walk",
            "random",
            "cellular",
            "rooms",
            "bsp"
        };
        int cur = 0;
        if(n.tech.algorithm == "singles") { 
            cur = 1; 
        } else if(n.tech.algorithm == "connect_areas") {
            cur = 2;
        } else if(n.tech.algorithm == "cellular_noise") { 
            cur = 3;
        } else if(n.tech.algorithm == "random_walk") { 
            cur = 4;
        } else if(n.tech.algorithm == "random") { 
            cur = 5;
        } else if(n.tech.algorithm == "cellular") { 
            cur = 6;
        } else if(n.tech.algorithm == "rooms") { 
            cur = 7;
        } else if(n.tech.algorithm == "bsp") { 
            cur = 8; 
        }

        if(ImGui::Combo("Algorithm", &cur, algos, IM_ARRAYSIZE(algos))) {
            n.tech.algorithm = algos[cur];
        }

        if(n.tech.algorithm == "voronoi") {
            ImGui::SliderInt("Border", &n.tech.border, 0, 10);
            ImGui::SliderFloat("Point Scale", &n.tech.point_scale, 0.01f, 1.0f, "%.3f");
            ImGui::SliderInt("Points", &n.tech.points, 1, 50);
            ImGui::SliderInt("Relaxations", &n.tech.relaxations, 0, 10);
            ImGui::Checkbox("Stamp", &n.tech.stamp);
            ImGui::SliderInt("Stamp Radius", &n.tech.stamp_radius, 1, 10);
            ImGui::SliderInt("Stamp Count", &n.tech.stamp_count, 1, 20);
        } else if(n.tech.algorithm == "singles") {
            ImGui::SliderInt("Border", &n.tech.border, 0, 10);
            ImGui::SliderInt("Threshold", &n.tech.threshold, 0, 10);
        } else if(n.tech.algorithm == "connect_areas") {
            ImGui::SliderInt("Border", &n.tech.connect_border, 0, 10);
        } else if(n.tech.algorithm == "cellular_noise") {
            ImGui::SliderInt("Border", &n.tech.border, 0, 10);
            ImGui::SliderFloat("Frequency", &n.tech.frequency, 0.001f, 0.1f, "%.4f");
            ImGui::SliderFloat("Jitter", &n.tech.jitter, 0.0f, 2.0f, "%.2f");
            ImGui::SliderFloat("Threshold", &n.tech.noise_threshold, -1.0f, 1.0f, "%.3f");
            const char* dists[] = {"euclidean","euclidean-sq","manhattan","hybrid"};
            int dist_cur = 0;
            if(n.tech.distance == "euclidean-sq") dist_cur=1;
            else if(n.tech.distance == "manhattan") dist_cur=2;
            else if(n.tech.distance == "hybrid") dist_cur=3;
            if(ImGui::Combo("Distance", &dist_cur, dists, IM_ARRAYSIZE(dists))) {
                n.tech.distance = dists[dist_cur];
            }
            ImGui::Checkbox("Use Gradient", &n.tech.use_gradient);
            if(n.tech.use_gradient) {
                ImGui::SliderFloat("Gradient Low", &n.tech.gradient_low, -1.0f, 0.0f, "%.3f");
                ImGui::SliderFloat("Gradient High", &n.tech.gradient_high, 0.0f, 1.0f, "%.3f");
            }
        } else if(n.tech.algorithm == "random_walk") {
            ImGui::SliderInt("Border", &n.tech.rw_border, 0, 10);
            ImGui::SliderFloat("Walk Density", &n.tech.walk_scale, 1.0f, 100.0f, "%.1f");
            ImGui::TextDisabled("(Lower = more walks)");
            ImGui::SliderFloat("Walk Length", &n.tech.walk_length_scale, 10.0f, 500.0f, "%.1f");
            ImGui::TextDisabled("(Lower = longer walks)");
        } else if(n.tech.algorithm == "random") {
            ImGui::SliderInt("Border", &n.tech.random_border, 0, 10);
            ImGui::SliderFloat("Live Cells", &n.tech.live_cells, 0.0f, 1.0f, "%.2f");
        } else if(n.tech.algorithm == "cellular") {
            ImGui::SliderInt("Border", &n.tech.ca_border, 0, 10);
            ImGui::SliderInt("Threshold Low", &n.tech.threshold_lo, 0, 8);
            ImGui::SliderInt("Threshold High", &n.tech.threshold_hi, 0, 8);
            ImGui::SliderInt("Iterations", &n.tech.iterations, 1, 50);
            ImGui::Checkbox("Connected Areas", &n.tech.connected_areas);
        } else if(n.tech.algorithm == "rooms") {
            ImGui::SliderInt("Border", &n.tech.rooms_border, 0, 10);
            ImGui::SliderInt("Room Count", &n.tech.room_count, 1, 200);
            ImGui::SliderInt("Min Room Width", &n.tech.min_room_w, 2, 50);
            ImGui::SliderInt("Max Room Width", &n.tech.max_room_w, n.tech.min_room_w, 100);
            ImGui::SliderInt("Min Room Height", &n.tech.min_room_h, 2, 50);
            ImGui::SliderInt("Max Room Height", &n.tech.max_room_h, n.tech.min_room_h, 100);
            
            const char* conn_modes[] = { "none", "sequential", "mst_loops" };
            int conn_cur = 0;
            if(n.tech.rooms_connection_mode == "sequential") {
                conn_cur = 1;
            } else if(n.tech.rooms_connection_mode == "mst_loops") { 
                conn_cur = 2;
            }

            if(ImGui::Combo("Connection", &conn_cur, conn_modes, IM_ARRAYSIZE(conn_modes))) {
                n.tech.rooms_connection_mode = conn_modes[conn_cur];
            }

            if(n.tech.rooms_connection_mode == "mst_loops") {
                ImGui::SliderFloat("Loop Chance", &n.tech.rooms_loop_chance, 0.0f, 1.0f, "%.2f");
            }
            ImGui::SliderFloat("Shape Variety", &n.tech.rooms_shape_chance, 0.0f, 1.0f, "%.2f");
            ImGui::TextDisabled("(Chance for triangle/pentagon/blob)");
        } else if(n.tech.algorithm == "bsp") {
            ImGui::SliderInt("Border", &n.tech.bsp_border, 0, 10);
            ImGui::SliderInt("Min Leaf Size", &n.tech.bsp_min_leaf, 4, 128);
            ImGui::SliderInt("Max Leaf Size", &n.tech.bsp_max_leaf, n.tech.bsp_min_leaf, 256);
            ImGui::SliderInt("Room Inset", &n.tech.bsp_room_inset, 0, 8);
            const char* conn_modes[] = {"none", "sequential", "mst_loops"};
            int conn_cur = 0;
            if(n.tech.bsp_connection_mode == "sequential") conn_cur = 1;
            else if(n.tech.bsp_connection_mode == "mst_loops") conn_cur = 2;
            if(ImGui::Combo("Connection", &conn_cur, conn_modes, IM_ARRAYSIZE(conn_modes))) {
                n.tech.bsp_connection_mode = conn_modes[conn_cur];
            }
            if(n.tech.bsp_connection_mode == "mst_loops") {
                ImGui::SliderFloat("Loop Chance", &n.tech.bsp_loop_chance, 0.0f, 1.0f, "%.2f");
            }
            ImGui::SliderFloat("Shape Variety", &n.tech.bsp_shape_chance, 0.0f, 1.0f, "%.2f");
            ImGui::TextDisabled("(Chance for triangle/pentagon/blob)");
        }
    }

    void mapgen::onRender()
    {
        if(ImGui::Begin("Map Node Editor", &m_shown)) {

            ed::SetCurrentEditor(m_context);
            ed::Begin("Map Graph");

            // Render nodes
            for(auto& n : m_nodes) {
                ed::BeginNode(n.id);
                // Scope ImGui IDs by node to avoid collisions across nodes
                ImGui::PushID(n.id.AsPointer());
                ImGui::TextUnformatted(n.label.c_str());

                if(n.type != NodeType::Start) {
                    ed::BeginPin(n.inPin, ed::PinKind::Input); 
                    // Scope ImGui IDs by pin
                    ImGui::PushID(n.inPin.AsPointer());
                    ImGui::TextUnformatted("In"); 
                    ImGui::PopID();
                    ed::EndPin();
                }
                ImGui::SameLine();
                if(n.type != NodeType::Output) {
                    ed::BeginPin(n.outPin, ed::PinKind::Output); 
                    // Scope ImGui IDs by pin
                    ImGui::PushID(n.outPin.AsPointer());
                    ImGui::TextUnformatted("Out"); 
                    ImGui::PopID();
                    ed::EndPin();
                }
                // Show technique type label
                if(n.type == NodeType::Technique) {
                    ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "%s", n.tech.algorithm.c_str());
                }
                ImGui::PopID();
                ed::EndNode();
            }

            // Render links
            for(auto const& l : m_links) {
                ed::Link(l.id, l.input_id, l.output_id);
            }

            // Handle creation of links
            if(ed::BeginCreate()) {
                ax::NodeEditor::PinId pinA, pinB;
                if(ed::QueryNewLink(&pinA, &pinB)) {
                    if(pinA && pinB && pinA != pinB) {
                        // Normalize: pinA is input
                        mapgen::Node* a = findNodeByPin(pinA);
                        mapgen::Node* b = findNodeByPin(pinB);
                        if(a && b) {
                            bool aIsOut = (a->outPin == pinA);
                            (void)b; // used via pinB below
                            ax::NodeEditor::PinId in = aIsOut ? pinB : pinA;
                            ax::NodeEditor::PinId out = aIsOut ? pinA : pinB;
                            // Disallow output->output or input->input
                            if(in && out) {
                                if(ed::AcceptNewItem()) {
                                    m_links.push_back({ ed::LinkId(m_next_unique_id++), in, out });
                                }
                            }
                        }
                    }
                }
            }
            ed::EndCreate();

            // Handle deletion of links and nodes
            if(ed::BeginDelete()) {
                ax::NodeEditor::LinkId linkId;
                while(ed::QueryDeletedLink(&linkId)) {
                    if(ed::AcceptDeletedItem()) {
                        m_links.erase(std::remove_if(m_links.begin(), m_links.end(), [&](auto const& L){ return L.id == linkId; }), m_links.end());
                    }
                }
                
                ax::NodeEditor::NodeId nodeId;
                while(ed::QueryDeletedNode(&nodeId)) {
                    if(ed::AcceptDeletedItem()) {
                        // Don't allow deletion of Start or Output nodes
                        Node* node = findNode(nodeId);
                        if(node && node->type == NodeType::Technique) {
                            // Remove any links connected to this node
                            m_links.erase(std::remove_if(m_links.begin(), m_links.end(), 
                                [&](auto const& L){ 
                                    return L.input_id == node->inPin || L.output_id == node->outPin; 
                                }), m_links.end());
                            // Remove the node
                            m_nodes.erase(std::remove_if(m_nodes.begin(), m_nodes.end(), 
                                [&](auto const& N){ return N.id == nodeId; }), m_nodes.end());
                            // Clear selection if this was selected
                            if(m_selected_node == nodeId) {
                                m_selected_node = ax::NodeEditor::NodeId();
                            }
                        }
                    }
                }
            }
            ed::EndDelete();

            // Click-to-select inside node editor; track canvas background clicks
            bool clicked_node_this_frame = false;
            bool canvas_bg_clicked = false;
            if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                auto hoveredNode = ed::GetHoveredNode();
                if(hoveredNode) {
                    m_selected_node = hoveredNode;
                    clicked_node_this_frame = true;
                } else if(ed::IsBackgroundClicked()) {
                    canvas_bg_clicked = true;
                }
            }

            ed::End();

            // Track selected nodes (must be queried after End())
            const int selectedCount = ed::GetSelectedObjectCount();
            if(selectedCount > 0) {
                std::vector<ax::NodeEditor::NodeId> selectedNodes;
                selectedNodes.resize(selectedCount);
                const int node_count = ed::GetSelectedNodes(selectedNodes.data(), static_cast<int>(selectedNodes.size()));
                if(node_count > 0) {
                    m_selected_node = selectedNodes[0];
                } else {
                    // If only links/pins are selected, clear selection
                    m_selected_node = ax::NodeEditor::NodeId();
                }
            } else {
                // Nothing selected; clear only if NodeEditor canvas background was clicked
                if(canvas_bg_clicked && !clicked_node_this_frame) {
                    m_selected_node = ax::NodeEditor::NodeId();
                }
            }

            ed::SetCurrentEditor(nullptr);

        }
        ImGui::End();

        if(ImGui::Begin("Map Settings", &m_shown)) {
            auto uvs_save = m_icons->getUVs("save");
            if(ImGui::ImageButton("##Save", 
                m_icons->id(), 
                ImVec2{ static_cast<float>(uvs_save.size.x), static_cast<float>(uvs_save.size.y) }, 
                ImVec2{ uvs_save.u0, uvs_save.v0 }, 
                ImVec2{ uvs_save.u1, uvs_save.v1 })
            ) {
                if(ImGui::Begin("##OpenDialogCommand")) {
                    // Save tile data and texture parameters to file here.
                    IGFD::FileDialogConfig config;
                    config.countSelectionMax = 1;
                    config.path = tr::resource::get_resource_path();
                    config.flags = ImGuiFileDialogFlags_Modal;
                    ImGuiFileDialog::Instance()->OpenDialog("ChooseFileDlgKey", "Choose File", "TOML Files{.toml},Json Files{.json}", config);
                }
                ImGui::End();
            }

            // display file dialog
            if(ImGuiFileDialog::Instance()->Display("ChooseFileDlgKey")) {
                if(ImGuiFileDialog::Instance()->IsOk()) { // action if OK
                    std::string filepathname = ImGuiFileDialog::Instance()->GetFilePathName();
                    saveToFile(filepathname);
                }
                
                // close
                ImGuiFileDialog::Instance()->Close();
            }

            // Toolbar
            if(ImGui::Button("Add Technique")) {
                Node n; n.id = ed::NodeId(m_next_unique_id++); 
                n.inPin = ed::PinId(m_next_unique_id++); 
                n.outPin = ed::PinId(m_next_unique_id++); 
                n.type = NodeType::Technique; 
                n.label = "Technique";
                m_nodes.push_back(std::move(n));
            }

            if(ImGui::Button("Generate")) {
                auto cfg = buildFromGraph();
                cfg["width"] = m_width;
                cfg["height"] = m_height;
                m_map->generate(cfg);
                m_mr->build();
            }

            if(ImGui::BeginTable("##GridLines", 2)) {

                ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed);

                IntSliderWithArrows("Width", 1, 200, m_width);
                IntSliderWithArrows("Height", 1, 200, m_height);

                ImGui::EndTable();
            }

            // Technique Settings for selected node
            ImGui::Separator();
            if(m_selected_node) {
                Node* selectedNode = findNode(m_selected_node);
                if(selectedNode && selectedNode->type == NodeType::Technique) {
                    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Technique Settings");
                    ImGui::Spacing();
                    // Scope all settings widgets under a unique ID to avoid collisions
                    ImGui::PushID(selectedNode->id.AsPointer());
                    renderTechniqueSettings(*selectedNode);
                    ImGui::PopID();
                } else {
                    ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Select a Technique node to edit settings");
                }
            } else {
                ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Select a Technique node to edit settings");
            }

        }
        ImGui::End();

        if(ImGui::Begin("Map Preview", &m_shown)) {
            // Resize the framebuffer if needed.
            auto content_size = ImGui::GetContentRegionAvail();
            if(content_size.x != m_scene_buffer->width<float>() || content_size.y != m_scene_buffer->height<float>()) {
                // enforce a minimum size
                m_scene_buffer->resize(
                    static_cast<size_t>(content_size.x < 16 ? 16 : content_size.x), 
                    static_cast<size_t>(content_size.y < 16 ? 16 : content_size.y)
                );
            }

            {
                tr::scope_guard<tr::framebuffer> scope(*m_scene_buffer);
                // Visible world extents depend on zoom
                const float vis_w = content_size.x / (m_zoom <= 0.0001f ? 0.0001f : m_zoom);
                const float vis_h = content_size.y / (m_zoom <= 0.0001f ? 0.0001f : m_zoom);
                auto camera = tr::CameraCreateOrtho(
                    0,
                    0,
                    vis_w,
                    vis_h,
                    -1.0f, 1.0f
                );
                auto view = calcViewMatrix({ 0, 0, vis_w, vis_h });
                m_mr->setProjection(camera);
                m_mr->setView(view);
                m_mr->onRender();
            }

            // Render the FBO texture to an imgui image button.
            // We disable frame padding to make the image button not have a button highlight border.
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
            // Implementation note. We use an ImageButton here rather than an Image so that the
            // ImGui window doesn't move when we click and drag around inside the animation view area.
            ImGui::ImageButton(
                "##MapPreviewImage",
                (ImTextureID) m_scene_buffer->getTextureId(), 
                ImGui::GetContentRegionAvail(), 
                ImVec2(0, 1), 
                ImVec2(1, 0)
            );
            const bool isHovered = ImGui::IsItemHovered();
            if(isHovered) {
                ImGuiIO& io = ImGui::GetIO();
                // Zoom with mouse wheel (center-anchored)
                if(io.MouseWheel != 0.0f) {
                    const float zoom_step = 1.1f; // ~10% per notch
                    const float old_zoom = m_zoom;
                    if(io.MouseWheel > 0.0f) m_zoom *= zoom_step;
                    if(io.MouseWheel < 0.0f) m_zoom /= zoom_step;
                    m_zoom = glm::clamp(m_zoom, 0.25f, 8.0f);
                    // Mouse-centered zoom: keep world point under cursor stable
                    if(m_zoom != old_zoom) {
                        const ImVec2 item_min = ImGui::GetItemRectMin();
                        const ImVec2 s = ImVec2(io.MousePos.x - item_min.x, io.MousePos.y - item_min.y);
                        const float inv_old = 1.0f / (old_zoom <= 0.0001f ? 0.0001f : old_zoom);
                        const float inv_new = 1.0f / (m_zoom <= 0.0001f ? 0.0001f : m_zoom);
                        m_pan_px.x += s.x * (inv_old - inv_new);
                        m_pan_px.y += s.y * (inv_old - inv_new);
                    }
                }
                // Right-click drag to pan (convert screen pixels to world units)
                if(ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
                    const ImVec2 d = io.MouseDelta;
                    if(d.x != 0.0f || d.y != 0.0f) {
                        const float inv_zoom = 1.0f / (m_zoom <= 0.0001f ? 0.0001f : m_zoom);
                        m_pan_px.x -= d.x * inv_zoom;
                        m_pan_px.y -= d.y * inv_zoom;
                    }
                }
            }
            ImGui::PopStyleVar();
        }
        ImGui::End();
    }

    void mapgen::onUpdate(float delta)
    {
        m_mr->onUpdate(static_cast<float>(delta));
    }

} // namespace debug