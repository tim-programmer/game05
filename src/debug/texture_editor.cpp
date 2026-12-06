#include <algorithm>
#include <climits>
#include <queue>
#include <regex>
#include <set>
#include <sstream>

#include <spdlog/spdlog.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "imgui_stdlib.h"
#include "ImGuiFileDialog.h"

#include "tr/resource.h"

#include "core_util.h"

#include "application.h"
#include "texture_editor.h"
#include "debug_icons.h"

namespace debug {

    namespace {

        /// Sets a maximum playback speed allowed for the animation controls.
        constexpr float playback_speed_max{ 120.0f };

        file_pair_list& GetFilePairList()
        {
            // XXX we should update if something in the resource directory changes.
            static file_pair_list texure_file_list;
            if(texure_file_list.empty()) {
                texure_file_list = tr::resource::GetFilesMatchingPattern({ "**/*.png", "**/*.tga" });
            }
            return texure_file_list;
        }

        const char* const swizzle_label[] = { "red", "green", "blue", "alpha", "zero", "one" };
        static_assert(static_cast<size_t>(tr::texture::swizzles::MAX) == IM_ARRAYSIZE(swizzle_label), 
            "Number of parameters to swizzle labels doesn't match the swizzle parameter enum.");
    }

    void IntSliderWithArrows(const std::string& label, int vmin, int vmax, std::array<int, 2>& value)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();

        ImGui::Text("%s", label.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("X");
        ImGui::TableNextColumn();

        std::string sliderx_label{ fmt::format("##{}X", label) };
        std::string leftx_arrow_label{ fmt::format("##{}XLeft", label) };
        if(ImGui::ArrowButton(leftx_arrow_label.c_str(), ImGuiDir::ImGuiDir_Left)) {
            if(--value[0] <= vmin) {
                value[0] = vmin;
            }
        }
        ImGui::SameLine();
        ImGui::SliderInt(sliderx_label.c_str(), &value[0], vmin, vmax);
        ImGui::SameLine();
        std::string rightx_arrow_label = fmt::format("##{}XRight", label);
        if(ImGui::ArrowButton(rightx_arrow_label.c_str(), ImGuiDir::ImGuiDir_Right)) {
            if(++value[0] >= vmax) {
                value[0] = vmax;
            }
        }
        ImGui::TableNextRow();

        ImGui::TableNextColumn();
        ImGui::TableNextColumn();
        ImGui::Text("Y");
        ImGui::TableNextColumn();

        std::string slidery_label{ fmt::format("##{}Y", label) };
        std::string lefty_arrow_label{ fmt::format("##{}YLeft", label) };
        if(ImGui::ArrowButton(lefty_arrow_label.c_str(), ImGuiDir::ImGuiDir_Left)) {
            if(--value[1] <= vmin) {
                value[1] = vmin;
            }
        }
        ImGui::SameLine();
        ImGui::SliderInt(slidery_label.c_str(), &value[1], vmin, vmax);
        ImGui::SameLine();
        std::string righty_arrow_label{ fmt::format("##{}YRight", label) };
        if(ImGui::ArrowButton(righty_arrow_label.c_str(), ImGuiDir::ImGuiDir_Right)) {
            if(++value[1] >= vmax) {
                value[1] = vmax;
            }
        }
    }

    bool SwizzleHelper(const char* const label, tr::texture::swizzles& swiz)
    {
        bool result{ false };
        if(ImGui::BeginCombo(label, swizzle_label[static_cast<size_t>(swiz)], ImGuiComboFlags_None)) {
            for(size_t n = 0; n < IM_ARRAYSIZE(swizzle_label); n++)
            {
                const bool is_selected = (static_cast<size_t>(swiz) == n); 
                if(ImGui::Selectable(swizzle_label[n], is_selected)) {
                    // Set texture swizzle setting
                    swiz = static_cast<tr::texture::swizzles>(n);
                    result = true;
                }
                if(is_selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        return result;
    }

    texture_editor::texture_editor()
        : m_icons(debug::GetDebugIconTextureAtlas())
    {
    }

    void texture_editor::init()
    {
    }

    void texture_editor::saveToFile(const std::string& filename)
    {
        if(filename.contains(".json")) {
            // save as json file.
            nlohmann::json tiles;
            tiles["texture"] = m_loaded_texture->toJson();
            if(m_margins[0] != 0 || m_margins[1] != 0) {
                tiles["margins"] = m_margins;
            }
            if(m_seperation[0] != 0 || m_seperation[1] != 0) {
                tiles["seperation"] = m_seperation;
            }
            if(m_region_size[0] != 0 || m_region_size[1] != 0) {
                tiles["region_size"] = m_region_size;
            }
            for(const auto&[c, name] : m_region_names) {
                if(!name.empty()) {
                    const int x{ c.x * (m_region_size[0] + m_seperation[0]) + m_margins[0] };
                    const int y{ c.y * (m_region_size[1] + m_seperation[1]) + m_margins[1] };
                    const int w{ c.w * (m_region_size[0] + m_seperation[0]) };
                    const int h{ c.h * (m_region_size[1] + m_seperation[1]) };
                    std::array<int, 4> icoords{ x, y, w, h };
                    tiles["clusters"][name] = icoords;
                }
            }

            tr::resource::save(filename, tiles.dump(4));
        } else {
            // save as toml file
            toml::value tiles;
            tiles["texture"] = m_loaded_texture->toToml();
            if(m_margins[0] != 0 || m_margins[1] != 0) {
                tiles["margins"] = m_margins;
            }
            if(m_seperation[0] != 0 || m_seperation[1] != 0) {
                tiles["seperation"] = m_seperation;
            }
            if(m_region_size[0] != 0 || m_region_size[1] != 0) {
                tiles["region_size"] = m_region_size;
            }
            for(const auto&[c, name] : m_region_names) {
                if(!name.empty()) {
                    const int x{ c.x * (m_region_size[0] + m_seperation[0]) + m_margins[0] };
                    const int y{ c.y * (m_region_size[1] + m_seperation[1]) + m_margins[1] };
                    const int w{ c.w * (m_region_size[0] + m_seperation[0]) };
                    const int h{ c.h * (m_region_size[1] + m_seperation[1]) };
                    tiles["clusters"][name] = toml::array{ x, y, w, h };
                }
            }

            for(const auto& [clusters, anim] : m_animations) {
                toml::array rects;
                for(const auto& r : clusters) {
                    const int x{ r.x * (m_region_size[0] + m_seperation[0]) + m_margins[0] };
                    const int y{ r.y * (m_region_size[1] + m_seperation[1]) + m_margins[1] };
                    rects.emplace_back(toml::array{ x, y });
                }

                if(!anim.name.empty()) {
                    tiles["animations"][anim.name] = toml::table{
                        { "width", m_region_size[0] },
                        { "height", m_region_size[1] },
                        { "frame_duration", anim.frame_duration },
                        { "loop", anim.looped },
                        { "rect", rects },
                    };
                }
            }

            tr::resource::save(filename, toml::format(tiles));
        } 

    }

    void texture_editor::loadFromFile(const std::string& filename)
    {
        m_region_names.clear();
        m_animations.clear();
        m_active_animation_frames.clear();
        m_active_drag_cluster = {};

        if(filename.contains(".json")) {
            // load as json
            auto j = tr::resource::load_json(filename);
            if(!j.contains("texture")) {
                spdlog::error("No `texture` in saved data!");
            } else {
                m_loaded_texture = core::application::get().getGraphics().createTextureFromJson(j["texture"]);
            }
            if(j.contains("margins") && j["margins"].is_array()) {
                auto& margins = j["margins"];
                if(margins.size() > 1) {
                    m_margins[0] = margins[0].get<int>();
                    m_margins[1] = margins[1].get<int>();
                } else if(margins.size() > 0) {
                    m_margins[1] = m_margins[0] = margins[0].get<int>();
                }
            }
            if(j.contains("seperation") && j["seperation"].is_array()) {
                auto& seperation = j["seperation"];
                if(seperation.size() > 1) {
                    m_seperation[0] = seperation[0].get<int>();
                    m_seperation[1] = seperation[1].get<int>();
                } else if(seperation.size() > 0) {
                    m_seperation[1] = m_seperation[0] = seperation[0].get<int>();
                }
            }
            if(j.contains("region_size") && j["region_size"].is_array()) {
                auto& region_size = j["region_size"];
                if(region_size.size() > 1) {
                    m_region_size[0] = region_size[0].get<int>();
                    m_region_size[1] = region_size[1].get<int>();
                } else if(region_size.size() > 0) {
                    m_region_size[1] = m_region_size[0] = region_size[0].get<int>();
                }
            }
            const int step_x = m_region_size[0] + m_seperation[0];
            const int step_y = m_region_size[1] + m_seperation[1];
            if (j.contains("clusters")) {
                if (step_x <= 0 || step_y <= 0) {
                    spdlog::error("Cannot load clusters: invalid region_size/seperation step ({}x{}).", step_x, step_y);
                } else {
                    for (const auto& [name, value] : j["clusters"].items()) {
                        cluster c;
                        if (value.is_array() && value.size() == 4) {
                            c.x = (value[0].get<int>() - m_margins[0]) / step_x;
                            c.y = (value[1].get<int>() - m_margins[1]) / step_y;
                            c.w = value[2].get<int>() / step_x;
                            c.h = value[3].get<int>() / step_y;
                            m_region_names[c] = name;
                        } else {
                            spdlog::error("cluster named {} does not have an array of 4 items as co-ordinates.", name);
                        }
                    }
                }
            }
        } else {
            // load as toml (default)
            auto t = tr::resource::load_toml(filename);
            if(t.contains("texture")) {
                m_loaded_texture = core::application::get().getGraphics().createTextureFromToml(t["texture"]);
            } else {
                spdlog::error("No `texture` in saved data!");
            }

            if(t.contains("margins")) {
                m_margins = toml::find<std::array<int, 2>>(t, "margins");
            }
            if(t.contains("seperation")) {
                m_seperation = toml::find<std::array<int, 2>>(t, "seperation");
            }
            if(t.contains("region_size")) {
                m_region_size = toml::find<std::array<int, 2>>(t, "region_size");
            }
            const int step_x = m_region_size[0] + m_seperation[0];
            const int step_y = m_region_size[1] + m_seperation[1];
            if (t.contains("clusters")) {
                if (step_x <= 0 || step_y <= 0) {
                    spdlog::error("Cannot load clusters: invalid region_size/seperation step ({}x{}).", step_x, step_y);
                } else {
                    for (const auto& [name, value] : t.at("clusters").as_table()) {
                        cluster c;
                        if (value.is_array() && value.size() == 4) {
                            c.x = static_cast<int>((value[0].as_integer() - m_margins[0]) / step_x);
                            c.y = static_cast<int>((value[1].as_integer() - m_margins[1]) / step_y);
                            c.w = static_cast<int>(value[2].as_integer() / step_x);
                            c.h = static_cast<int>(value[3].as_integer() / step_y);
                            m_region_names[c] = name;
                        } else {
                            spdlog::error("cluster named {} does not have an array of 4 items as co-ordinates.", name);
                        }
                    }
                }
            }

            if (t.contains("animations")) {
                if (step_x <= 0 || step_y <= 0) {
                    spdlog::error("Cannot load animations: invalid region_size/seperation step ({}x{}).", step_x, step_y);
                } else {
                    for (const auto& [anim_name, value] : t.at("animations").as_table()) {
                        animation_info ainfo{
                            .name = anim_name,
                        };

                        int width = m_region_size[0];
                        int height = m_region_size[1];

                        if (value.contains("loop") && value.at("loop").is_boolean())
                            ainfo.looped = value.at("loop").as_boolean();
                        if (value.contains("frame_duration") && value.at("frame_duration").is_floating())
                            ainfo.frame_duration = static_cast<float>(value.at("frame_duration").as_floating());
                        if (value.contains("width") && value.at("width").is_integer())
                            width = static_cast<int>(value.at("width").as_integer());
                        if (value.contains("height") && value.at("height").is_integer())
                            height = static_cast<int>(value.at("height").as_integer());

                        const int tile_w = std::max(1, width / step_x);
                        const int tile_h = std::max(1, height / step_y);
                        cluster_list rects;
                        if (value.contains("rect") && value.at("rect").is_array()) {
                            for (const auto& r : value.at("rect").as_array()) {
                                if (!r.is_array() || r.size() < 2)
                                    continue;
                                const int x = static_cast<int>((r[0].as_integer() - m_margins[0]) / step_x);
                                const int y = static_cast<int>((r[1].as_integer() - m_margins[1]) / step_y);
                                rects.emplace_back(cluster{ x, y, tile_w, tile_h });
                            }
                        }

                        m_animations[rects] = ainfo;
                    }
                }
            }
        }
    }

    void texture_editor::SaveLoadDialog()
    {
        auto uvs_load = m_icons->getUVs("load");
        if (ImGui::ImageButton("##Load",
            m_icons->id(),
            ImVec2{ static_cast<float>(uvs_load.size.x), static_cast<float>(uvs_load.size.y) },
            ImVec2{ uvs_load.u0, uvs_load.v0 },
            ImVec2{ uvs_load.u1, uvs_load.v1 })) {
            m_was_saving = false;
            IGFD::FileDialogConfig config;
            config.countSelectionMax = 1;
            config.path = tr::resource::get_resource_path();
            config.flags = ImGuiFileDialogFlags_Modal;
            ImGuiFileDialog::Instance()->OpenDialog("TextureEditorFileDlgKey", "Choose File", "TOML Files{.toml},Json Files{.json}", config);
        }

        ImGui::SameLine();

        auto uvs_save = m_icons->getUVs("save");
        if (ImGui::ImageButton("##Save",
            m_icons->id(),
            ImVec2{ static_cast<float>(uvs_save.size.x), static_cast<float>(uvs_save.size.y) },
            ImVec2{ uvs_save.u0, uvs_save.v0 },
            ImVec2{ uvs_save.u1, uvs_save.v1 })) {
            m_was_saving = true;
            IGFD::FileDialogConfig config;
            config.countSelectionMax = 1;
            config.path = tr::resource::get_resource_path();
            config.flags = ImGuiFileDialogFlags_Modal;
            ImGuiFileDialog::Instance()->OpenDialog("TextureEditorFileDlgKey", "Choose File", "TOML Files{.toml},Json Files{.json}", config);
        }

        // display file dialog
        if (ImGuiFileDialog::Instance()->Display("TextureEditorFileDlgKey")) {
            if(ImGuiFileDialog::Instance()->IsOk()) { // action if OK
                std::string filepathname = ImGuiFileDialog::Instance()->GetFilePathName();
                if(m_was_saving) {
                    saveToFile(filepathname);
                } else {
                    loadFromFile(filepathname);
                }
            }
            
            // close
            ImGuiFileDialog::Instance()->Close();
        }
    }

    void texture_editor::SelectImage()
    {
        ImGui::Begin("Resources", &m_shown);
        
        bool filter_changed{ false };

        if(ImGui::Button("Select")) {
            if(m_selected_file.empty()) {
                spdlog::debug("No file selected.");
            } else {
                m_shown = false;
            }

            if(m_select_fn) {
                m_select_fn(m_selected_file, m_loaded_texture);
            }
        }

        if(ImGui::InputText("Filter", &m_filter_text)) {
            filter_changed = true;
        }
        ImGui::Checkbox("Use Regular Expression", &m_use_regex);
        ImGui::Checkbox("Match Path as well as filename", &m_match_path);

        ImGui::BeginChild("Image Files");
        if(!m_filter_text.empty() && filter_changed) {
            m_filtered_files.clear();
            if(m_use_regex) {
                try {
                    std::regex pattern(m_filter_text);
                    for(auto& [stem, file] : GetFilePairList()) {
                        if(m_match_path) {
                            if(std::regex_match(file, pattern)) {
                                m_filtered_files.emplace_back(std::make_pair(stem, file));
                            }
                        } else {
                            if(std::regex_match(stem, pattern)) {
                                m_filtered_files.emplace_back(std::make_pair(stem, file));
                            }
                        }
                    }
                } catch(std::regex_error& e) {
                    spdlog::error("Invalid expression for pattern.", e.what());
                }
            } else {
                // Simple pattern match
                for(auto& [stem, file] : GetFilePairList()) {
                    if(m_match_path) {
                        if(file.contains(m_filter_text)) {
                            m_filtered_files.emplace_back(std::make_pair(stem, file));
                        }
                    } else {
                        if(stem.contains(m_filter_text)) {
                            m_filtered_files.emplace_back(std::make_pair(stem, file));
                        }
                    }
                }
            }
        }

        int index = 0;
        for(auto& [stem, file] : (m_filter_text.empty()) ? GetFilePairList() : m_filtered_files) {
            bool is_selected{ false };
            if(m_texture_selected != -1 && index == m_texture_selected) {
                is_selected = true;
            }
            auto str{ fmt::format("{}", stem) };
            is_selected = ImGui::Selectable(str.c_str(), is_selected);
            ImGui::SetItemTooltip("%s", file.c_str());
            if(is_selected) {
                m_texture_selected = index;
                if(m_filter_text.empty()) {
                    m_selected_file = GetFilePairList()[m_texture_selected].second;
                    // spdlog::debug("select file {}, index {} from main list.", m_selected_file, m_texture_selected);
                } else {
                    m_selected_file = m_filtered_files[m_texture_selected].second;
                    // spdlog::debug("select file {}, index {} from filtered list.", m_selected_file, m_texture_selected);
                }
                ImGui::SetItemDefaultFocus();
            }
            ++index;
        }
        ImGui::EndChild();
        ImGui::End();
    }

    void texture_editor::clusterSelector(int selected_texture)
    {
        ImGui::Begin("Texture Clusters");
        if(selected_texture != m_texture_selected) {
            // we selected something different so load and display.
            m_loaded_texture = core::application::get().getGraphics().createTexture(m_selected_file, false);
            // Clearing the texture scale factor forces it to be re-calculated,
            // so the texture will display nicely when changed.
            m_texture_scale = 0.0f;
            // Reset the list of region names if swapping to a different image file.
            m_region_names.clear();
            m_region_name.clear();
            // spdlog::debug("Clear region name 2");
        }

        auto uvs_reset = m_icons->getUVs("reload_button");
        if(ImGui::ImageButton("Reset", 
            m_icons->id(), 
            ImVec2{ static_cast<float>(uvs_reset.size.x), static_cast<float>(uvs_reset.size.y) }, 
            ImVec2{ uvs_reset.u0, uvs_reset.v0 }, 
            ImVec2{ uvs_reset.u1, uvs_reset.v1 })
        ) {
            spdlog::info("Reset texture and reload");
            m_texture_scale = 0;
        }
        ImGui::SetItemTooltip("Reset Zoom");
        ImGui::SameLine();
        auto uvs_plus = m_icons->getUVs("plus-circle");
        if(ImGui::ImageButton("ZoomIn", 
            m_icons->id(), 
            ImVec2{ static_cast<float>(uvs_plus.size.x), static_cast<float>(uvs_plus.size.y) }, 
            ImVec2{ uvs_plus.u0, uvs_plus.v0 }, 
            ImVec2{ uvs_plus.u1, uvs_plus.v1 })
        ) {
            m_texture_scale *= 1.1f;
            if(m_texture_scale >= 10.0f) {
                m_texture_scale = 10.0f;
            }
        }
        ImGui::SetItemTooltip("Zoom in");
        ImGui::SameLine();

        auto uvs_minus = m_icons->getUVs("minus-circle");
        if(ImGui::ImageButton("ZoomOut", 
            m_icons->id(), 
            ImVec2{ static_cast<float>(uvs_minus.size.x), static_cast<float>(uvs_minus.size.y) }, 
            ImVec2{ uvs_minus.u0, uvs_minus.v0 }, 
            ImVec2{ uvs_minus.u1, uvs_minus.v1 })
        ) {
            m_texture_scale /= 1.1f;
            if(m_texture_scale < 0.5f) {
                m_texture_scale = 0.5f;
            }
        }
        ImGui::SetItemTooltip("Zoom out");

        if(m_loaded_texture) {
            if(ImGui::BeginChild("LoadedTexture")) {
                m_cluster_editor_active = true;
                m_animation_editor_active = false;

                ImVec2 start{ ImGui::GetCursorScreenPos() };

                const ImVec2 avail = ImGui::GetContentRegionAvail();
                const float tex_w = m_loaded_texture->width<float>();
                const float tex_h = m_loaded_texture->height<float>();
                // Aspect ratio if needed later for optional centering logic.
                // (Currently not used directly; kept commented for clarity.)
                // const float tex_aspect = tex_w / tex_h;
                // Fit scale (scale that makes texture fit inside available region preserving aspect).
                const float fit_scale = std::min(avail.x / tex_w, avail.y / tex_h);
                if(core::are_equal(m_texture_scale, 0.0f) || m_texture_scale < 0.0f) {
                    // Treat m_texture_scale as relative (1.0 == fit).
                    m_texture_scale = 1.0f;
                }
                // Display scale is fit_scale * relative zoom factor.
                const float display_scale = fit_scale * m_texture_scale;
                
                // Compute desired size and check for vertical cropping.
                const auto scale_result = computeDesiredSize(avail, tex_w, tex_h, display_scale);
                const ImVec2 desired_size = scale_result.desired_size;
                
                // Compute UV window with cropping applied.
                const auto uv_window = computeUVWindow(scale_result.vertical_crop, 
                                                        scale_result.full_zoom_height, desired_size);
                
                // Update pan offsets to keep UV window in bounds.
                updatePanOffsets(uv_window.uv_width, uv_window.uv_height);
                
                // We disable frame padding to make the image button not have a button highlight border.
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
                ImGui::PushStyleColor(ImGuiCol_Button, 
                    ImVec4(m_texture_bkgnd_color[0], m_texture_bkgnd_color[1], m_texture_bkgnd_color[2], m_texture_bkgnd_color[3])
                );
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, 
                    ImVec4(m_texture_bkgnd_color[0], m_texture_bkgnd_color[1], m_texture_bkgnd_color[2], m_texture_bkgnd_color[3])
                );
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, 
                    ImVec4(m_texture_active_color[0], m_texture_active_color[1], m_texture_active_color[2], m_texture_active_color[3])
                );

                const ImVec2 uv0 = uv_window.uv0;
                const ImVec2 uv1 = uv_window.uv1;
                //ImGui::SetCursorScreenPos(start);
                ImGui::ImageButton("##LoadedTexture", m_loaded_texture->id(), desired_size, uv0, uv1);
                
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
                ImGui::PopStyleVar();

                const bool isHovered = ImGui::IsItemHovered();
                // const bool isActive = ImGui::IsItemActive();
                // const bool isFocused = ImGui::IsItemFocused();
                // ImVec2 mousePositionAbsolute = ImGui::GetMousePos();
                // ImVec2 screenPositionAbsolute = ImGui::GetItemRectMin();
                // ImVec2 mousePositionRelative = ImVec2(mousePositionAbsolute.x - screenPositionAbsolute.x, mousePositionAbsolute.y - screenPositionAbsolute.y);
                // ImGui::Text("Is item active? %s", isActive ? "Yes" : "No");
                // ImGui::Text("Is mouse over screen? %s", isHovered ? "Yes" : "No");
                // ImGui::Text("Is screen focused? %s", isFocused ? "Yes" : "No");
                // ImGui::Text("Position: %f, %f", mousePositionRelative.x, mousePositionRelative.y);
                // ImGui::Text("Mouse clicked: %s", ImGui::IsMouseDown(ImGuiMouseButton_Left) ? "Yes" : "No");

                // ImGui::Text("Mouse Dragging -- Left Button:   %s", ImGui::IsMouseDragging(ImGuiMouseButton_Left) ? "Yes" : "No");
                // ImGui::Text("Mouse Dragging -- Middle Button: %s", ImGui::IsMouseDragging(ImGuiMouseButton_Middle) ? "Yes" : "No");
                // ImGui::Text("Mouse Dragging -- Right Button:  %s", ImGui::IsMouseDragging(ImGuiMouseButton_Right) ? "Yes" : "No");

                ImGuiIO& io = ImGui::GetIO();
                // Store selected region coordinates on left-click when region size is set.
                // (This code is now handled by the drag selection logic below)
                if(false && m_region_size[0] > 0 && m_region_size[1] > 0 && ImGui::IsItemClicked(ImGuiMouseButton_Left) && isHovered) {
                    // Starting a new cluster selection clears existing clusters
                    // m_clusters.clear();
                    m_active_drag_cluster.reset();
                    m_region_name.clear();
                }
                // Drag-select clusters in tile space
                if(isHovered && m_region_size[0] > 0 && m_region_size[1] > 0) {
                    const float uv_span_x = uv1.x - uv0.x;
                    const float uv_span_y = uv1.y - uv0.y;
                    auto mouse_to_tex = [&](ImVec2 mouse_rel){
                        const float uv_mouse_x = uv0.x + (mouse_rel.x / desired_size.x) * uv_span_x;
                        const float uv_mouse_y = uv0.y + (mouse_rel.y / desired_size.y) * uv_span_y;
                        return ImVec2{ uv_mouse_x * tex_w, uv_mouse_y * tex_h };
                    };
                    auto tex_to_tile = [&](float tx, float ty)->std::optional<std::pair<int,int>>{
                        const int margin_x = m_margins[0];
                        const int margin_y = m_margins[1];
                        const int region_w = m_region_size[0];
                        const int region_h = m_region_size[1];
                        const int sep_x = m_seperation[0];
                        const int sep_y = m_seperation[1];
                        if(tx < margin_x || ty < margin_y) {
                            return std::nullopt;
                        }
                        const int idx_x = static_cast<int>(std::floor((tx - margin_x) / (region_w + sep_x)));
                        const int idx_y = static_cast<int>(std::floor((ty - margin_y) / (region_h + sep_y)));
                        // compute origin and ensure point lies inside tile (not separation)
                        const int origin_x = margin_x + idx_x * (region_w + sep_x);
                        const int origin_y = margin_y + idx_y * (region_h + sep_y);
                        if(tx >= origin_x && tx < origin_x + region_w && ty >= origin_y && ty < origin_y + region_h) {
                            return std::make_pair(idx_x, idx_y);
                        }
                        return std::nullopt;
                    };

                    if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        const ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel{ mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const ImVec2 texp = mouse_to_tex(mouse_rel);
                        if(auto tile = tex_to_tile(texp.x, texp.y)) {
                            // Check if clicked tile is in an existing cluster
                            bool found_cluster = false;
                            for(const auto& [clust, name] : m_region_names) {
                                if(tile->first >= clust.x && tile->first < clust.x + clust.w &&
                                    tile->second >= clust.y && tile->second < clust.y + clust.h) {
                                    // Select this existing cluster
                                    m_active_drag_cluster = clust;
                                    // spdlog::debug("Set3 active drag cluster: {}x{} ({}x{})", m_active_drag_cluster->x, m_active_drag_cluster->y, m_active_drag_cluster->w, m_active_drag_cluster->h);
                                    m_region_name = name;
                                    found_cluster = true;
                                    break;
                                }
                            }
                            if(!found_cluster) {
                                // Persist any existing active cluster before starting a new one
                                if(m_active_drag_cluster.has_value()) {
                                    for(const auto& [clust2, name2] : m_region_names) {
                                        if(m_active_drag_cluster->x == clust2.x &&
                                            m_active_drag_cluster->y == clust2.y &&
                                            m_active_drag_cluster->w == clust2.w &&
                                            m_active_drag_cluster->h == clust2.h) {
                                            break;
                                        }
                                    }
                                }
                                // Start new drag selection
                                m_is_dragging = true;
                                m_drag_start_tile = *tile;
                                m_active_drag_cluster = cluster{ tile->first, tile->second, 1, 1 };
                                // spdlog::debug("Set4 active drag cluster: {}x{} ({}x{})", m_active_drag_cluster->x, m_active_drag_cluster->y, m_active_drag_cluster->w, m_active_drag_cluster->h);
                                m_region_name.clear();
                                // spdlog::debug("Clear region name 4");
                            }
                        }
                    } else if(m_is_dragging && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                        const ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel{ mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const ImVec2 texp = mouse_to_tex(mouse_rel);
                        if(auto tile = tex_to_tile(texp.x, texp.y)) {
                            int x0 = m_drag_start_tile.first;
                            int y0 = m_drag_start_tile.second;
                            int x1 = tile->first;
                            int y1 = tile->second;
                            int cx = std::min(x0, x1);
                            int cy = std::min(y0, y1);
                            int cw = std::abs(x1 - x0) + 1;
                            int ch = std::abs(y1 - y0) + 1;
                            m_active_drag_cluster = cluster{ cx, cy, cw, ch };
                            // spdlog::debug("Set1 active drag cluster: {}x{} ({}x{})", m_active_drag_cluster->x, m_active_drag_cluster->y, m_active_drag_cluster->w, m_active_drag_cluster->h);
                        }
                    } else if(m_is_dragging && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
                        // Finish drag
                        m_is_dragging = false;
                    } else if(ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                        // Right-click to remove entire cluster
                        const ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel{ mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const ImVec2 texp = mouse_to_tex(mouse_rel);
                        if(auto tile = tex_to_tile(texp.x, texp.y)) {
                            // Find and remove cluster containing this tile
                            for(auto it = m_region_names.begin(); it != m_region_names.end(); ) {
                                const auto& clust = it->first;
                                if(tile->first >= clust.x && tile->first < clust.x + clust.w &&
                                    tile->second >= clust.y && tile->second < clust.y + clust.h) {
                                    spdlog::debug("Remove cluster at {}x{} ({}x{}) named {}", 
                                        clust.x, clust.y, clust.w, clust.h, it->second);
                                    // Reset active cluster if this was it
                                    if(m_active_drag_cluster && m_active_drag_cluster->x == clust.x && 
                                        m_active_drag_cluster->y == clust.y &&
                                        m_active_drag_cluster->w == clust.w && 
                                        m_active_drag_cluster->h == clust.h) {
                                        m_active_drag_cluster.reset();
                                        m_region_name.clear();
                                        spdlog::debug("Clear region name (cluster removed)");
                                    }
                                    it = m_region_names.erase(it);
                                    break;
                                } else {
                                    ++it;
                                }
                            }
                        }
                    }
                }
                if (m_is_dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
                    m_is_dragging = false;
                if(isHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle) && m_texture_scale > 1.0f) {
                    // Panning only meaningful when zoomed in (cropped view).
                    const float uv_range_x = uv1.x - uv0.x; // == uv_width when zoomed
                    const float uv_range_y = uv1.y - uv0.y;
                    m_dx -= io.MouseDelta.x * uv_range_x / desired_size.x;
                    m_dy -= io.MouseDelta.y * uv_range_y / desired_size.y;
                    m_dx = std::clamp(m_dx, 0.0f, 1.0f - uv_range_x);
                    m_dy = std::clamp(m_dy, 0.0f, 1.0f - uv_range_y);
                }

                if(isHovered && io.MouseWheel != 0.0f && ImGui::IsKeyDown(ImGuiKey_LeftCtrl)) {
                    const float zoom_factor = (io.MouseWheel > 0) ? 1.1f : 0.9f;
                    const float new_rel_scale = std::clamp(m_texture_scale * zoom_factor, 0.1f, 32.0f);
                    // Keep mouse position stable when zooming in/out (only when zoom > 1).
                    if(m_texture_scale > 1.0f || new_rel_scale > 1.0f) {
                        ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel = { mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const float prev_uv_width = 1.0f / std::max(m_texture_scale, 1.0f);
                        const float prev_uv_height = 1.0f / std::max(m_texture_scale, 1.0f);
                        const float prev_uv0_x = (m_texture_scale <= 1.0f) ? 0.0f : m_dx;
                        const float prev_uv0_y = (m_texture_scale <= 1.0f) ? 0.0f : m_dy;
                        const float prev_uv1_x = prev_uv0_x + prev_uv_width;
                        const float prev_uv1_y = prev_uv0_y + prev_uv_height;
                        // UV under mouse before zoom.
                        const float uv_mouse_x = prev_uv0_x + (mouse_rel.x / desired_size.x) * (prev_uv1_x - prev_uv0_x);
                        const float uv_mouse_y = prev_uv0_y + (mouse_rel.y / desired_size.y) * (prev_uv1_y - prev_uv0_y);
                        // New window size.
                        const float new_uv_width = 1.0f / std::max(new_rel_scale, 1.0f);
                        const float new_uv_height = 1.0f / std::max(new_rel_scale, 1.0f);
                        // Position new window so mouse UV stays fixed.
                        float new_uv0_x = uv_mouse_x - (mouse_rel.x / desired_size.x) * new_uv_width;
                        float new_uv0_y = uv_mouse_y - (mouse_rel.y / desired_size.y) * new_uv_height;
                        new_uv0_x = std::clamp(new_uv0_x, 0.0f, 1.0f - new_uv_width);
                        new_uv0_y = std::clamp(new_uv0_y, 0.0f, 1.0f - new_uv_height);
                        m_dx = (new_rel_scale <= 1.0f) ? 0.0f : new_uv0_x;
                        m_dy = (new_rel_scale <= 1.0f) ? 0.0f : new_uv0_y;
                    }
                    m_texture_scale = new_rel_scale;
                }

                ImDrawList* drawList = ImGui::GetWindowDrawList();

                if(m_region_size[0] > 0 && m_region_size[1] > 0) {
                    // Revised grid drawing with consistent margins and outer border under zoom/pan.
                    const float uv_span_x = uv1.x - uv0.x; // visible UV width
                    const float uv_span_y = uv1.y - uv0.y; // visible UV height

                    // Helper lambdas to map texture pixel -> screen (returns position even if slightly outside visible)
                    auto visible_pixel_x = [&](float px)->std::optional<float> {
                        const float rel = (px / tex_w - uv0.x) / uv_span_x;
                        const float sx = start.x + rel * desired_size.x;
                        // Allow small margin outside visible area to handle floating point edge cases
                        if(sx < start.x - 2.0f || sx > start.x + desired_size.x + 2.0f) {
                            return std::nullopt;
                        }
                        return sx;
                    };
                    auto visible_pixel_y = [&](float py)->std::optional<float> {
                        const float rel = (py / tex_h - uv0.y) / uv_span_y;
                        const float sy = start.y + rel * desired_size.y;
                        if(sy < start.y - 2.0f || sy > start.y + desired_size.y + 2.0f) {
                            return std::nullopt;
                        }
                        return sy;
                    };

                    // Determine number of regions that fit horizontally/vertically starting at margins.
                    const int margin_x = m_margins[0];
                    const int margin_y = m_margins[1];
                    const int region_w = m_region_size[0];
                    const int region_h = m_region_size[1];
                    const int sep_x = m_seperation[0];
                    const int sep_y = m_seperation[1];

                    int regions_x = 0; 
                    {
                        int cursor = margin_x;
                        // Count regions ensuring space for trailing right margin (tex_w - margin_x)
                        while(cursor + region_w <= static_cast<int>(tex_w) - margin_x) {
                            ++regions_x;
                            cursor += region_w + sep_x;
                        }
                    }

                    int regions_y = 0;
                    {
                        int cursor = margin_y;
                        while(cursor + region_h <= static_cast<int>(tex_h) - margin_y) {
                            ++regions_y;
                            cursor += region_h + sep_y;
                        }
                    }

                    if(regions_x > 0 && regions_y > 0) {
                        const float grid_left_px = static_cast<float>(margin_x);
                        const float grid_top_px = static_cast<float>(margin_y);
                        // Far edge of last region (may be < right border if regions do not fill space exactly)
                        const float last_region_right_px = grid_left_px + regions_x * region_w + (regions_x - 1) * sep_x;
                        const float last_region_bottom_px = grid_top_px + regions_y * region_h + (regions_y - 1) * sep_y;
                        // Outer borders (symmetric margins)
                        const float grid_right_border_px = static_cast<float>(tex_w - margin_x);
                        const float grid_bottom_border_px = static_cast<float>(tex_h - margin_y);

                        // Desaturate areas outside margins (left/top/right/bottom) within visible window.
                        auto to_screen_x = [&](float tex_px){
                            float rel = (tex_px / tex_w - uv0.x) / uv_span_x;
                            return start.x + rel * desired_size.x;
                        };
                        auto to_screen_y = [&](float tex_py){
                            float rel = (tex_py / tex_h - uv0.y) / uv_span_y;
                            return start.y + rel * desired_size.y;
                        };
                        const ImU32 shade_col = IM_COL32(0, 0, 0, 128);
                        // Left margin shade
                        if(margin_x > 0) {
                            const float sx0 = to_screen_x(uv0.x * tex_w);
                            const float sx1 = to_screen_x(grid_left_px);
                            const float sy0 = to_screen_y(uv0.y * tex_h);
                            const float sy1 = to_screen_y(grid_bottom_border_px);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }
                        // Top margin shade
                        if(margin_y > 0) {
                            const float sx0 = to_screen_x(grid_left_px);
                            const float sx1 = to_screen_x(grid_right_border_px);
                            const float sy0 = to_screen_y(uv0.y * tex_h);
                            const float sy1 = to_screen_y(grid_top_px);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }
                        // Right margin shade
                        if(margin_x > 0) {
                            const float sx0 = to_screen_x(grid_right_border_px);
                            const float sx1 = to_screen_x(uv1.x * tex_w);
                            const float sy0 = to_screen_y(uv0.y * tex_h);
                            const float sy1 = to_screen_y(grid_bottom_border_px);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }
                        // Bottom margin shade
                        if(margin_y > 0) {
                            const float sx0 = to_screen_x(grid_left_px);
                            const float sx1 = to_screen_x(grid_right_border_px);
                            const float sy0 = to_screen_y(grid_bottom_border_px);
                            const float sy1 = to_screen_y(uv1.y * tex_h);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }

                        // Draw vertical lines (tile outer edges). Skip interior edges when separation > 0
                        for(int i = 0; i <= regions_x; ++i) {
                            if(sep_x > 0 && i > 0 && i < regions_x) {
                                continue; // interior boundaries handled by inset lines
                            }
                            float px = grid_left_px + i * (region_w + sep_x);
                            if(i == regions_x) {
                                px = last_region_right_px; // far edge of last region
                            }
                            auto sx_opt = visible_pixel_x(px);
                            if(!sx_opt) {
                                continue;
                            }
                            // Line spans from grid top to bottom, clamp to visible area
                            auto sy_top_opt = visible_pixel_y(grid_top_px);
                            auto sy_bottom_opt = visible_pixel_y(last_region_bottom_px);
                            float sy_top = sy_top_opt.value_or(start.y);
                            float sy_bottom = sy_bottom_opt.value_or(start.y + desired_size.y);
                            drawList->AddLine({ *sx_opt, sy_top }, { *sx_opt, sy_bottom }, 0xffffffff, 1.0f);
                        }

                        // Draw horizontal lines (tile outer edges). Skip interior edges when separation > 0
                        for(int j = 0; j <= regions_y; ++j) {
                            if(sep_y > 0 && j > 0 && j < regions_y) {
                                continue; // interior boundaries handled by inset lines
                            }
                            float py = grid_top_px + j * (region_h + sep_y);
                            if(j == regions_y) {
                                py = last_region_bottom_px;
                            }
                            auto sy_opt = visible_pixel_y(py);
                            if(!sy_opt) {
                                continue;
                            }
                            // Line spans from grid left to right, clamp to visible area
                            auto sx_left_opt = visible_pixel_x(grid_left_px);
                            auto sx_right_opt = visible_pixel_x(last_region_right_px);
                            float sx_left = sx_left_opt.value_or(start.x);
                            float sx_right = sx_right_opt.value_or(start.x + desired_size.x);
                            drawList->AddLine({ sx_left, *sy_opt }, { sx_right, *sy_opt }, 0xffffffff, 1.0f);
                        }

                        // Shade separation areas (vertical gaps between regions)
                        if(sep_x > 0) {
                            for(int i = 0; i < regions_x - 1; ++i) {
                                float gap_start_px = grid_left_px + i * (region_w + sep_x) + region_w;
                                float gap_end_px = gap_start_px + sep_x;
                                float sx0 = to_screen_x(gap_start_px);
                                float sx1 = to_screen_x(gap_end_px);
                                float sy0 = to_screen_y(grid_top_px);
                                float sy1 = to_screen_y(last_region_bottom_px);
                                drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                            }
                        }
                        // Shade separation areas (horizontal gaps between regions)
                        if(sep_y > 0) {
                            for(int j = 0; j < regions_y - 1; ++j) {
                                float gap_start_py = grid_top_px + j * (region_h + sep_y) + region_h;
                                float gap_end_py = gap_start_py + sep_y;
                                float sx0 = to_screen_x(grid_left_px);
                                float sx1 = to_screen_x(last_region_right_px);
                                float sy0 = to_screen_y(gap_start_py);
                                float sy1 = to_screen_y(gap_end_py);
                                drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                            }
                        }

                        // Interior separation gridlines (drawn just inside tiles adjacent to separation gaps)
                        if(region_w > 0 && sep_x > 0) {
                            const ImU32 sep_line_col = IM_COL32(255, 255, 255, 200);
                            for(int i = 0; i < regions_x - 1; ++i) {
                                float left_origin_px = grid_left_px + i * (region_w + sep_x);
                                float right_origin_px = left_origin_px + region_w + sep_x;
                                float px_left_inside = left_origin_px + region_w;
                                float px_right_inside = right_origin_px;
                                if(auto sx_left_inside = visible_pixel_x(px_left_inside)) {
                                    auto sy_top_opt = visible_pixel_y(grid_top_px);
                                    auto sy_bottom_opt = visible_pixel_y(last_region_bottom_px);
                                    float sy_top = sy_top_opt.value_or(start.y);
                                    float sy_bottom = sy_bottom_opt.value_or(start.y + desired_size.y);
                                    drawList->AddLine(ImVec2(*sx_left_inside, sy_top), ImVec2(*sx_left_inside, sy_bottom), sep_line_col, 1.0f);
                                }
                                if(auto sx_right_inside = visible_pixel_x(px_right_inside)) {
                                    auto sy_top_opt = visible_pixel_y(grid_top_px);
                                    auto sy_bottom_opt = visible_pixel_y(last_region_bottom_px);
                                    float sy_top = sy_top_opt.value_or(start.y);
                                    float sy_bottom = sy_bottom_opt.value_or(start.y + desired_size.y);
                                    drawList->AddLine(ImVec2(*sx_right_inside, sy_top), ImVec2(*sx_right_inside, sy_bottom), sep_line_col, 1.0f);
                                }
                            }
                        }
                        if(region_h > 0 && sep_y > 0) {
                            const ImU32 sep_line_col = IM_COL32(255, 255, 255, 200);
                            for(int j = 0; j < regions_y - 1; ++j) {
                                float top_origin_py = grid_top_px + j * (region_h + sep_y);
                                float bottom_origin_py = top_origin_py + region_h + sep_y;
                                float py_top_inside = top_origin_py + region_h;
                                float py_bottom_inside = bottom_origin_py;
                                if(auto sy_top_inside = visible_pixel_y(py_top_inside)) {
                                    auto sx_left_opt = visible_pixel_x(grid_left_px);
                                    auto sx_right_opt = visible_pixel_x(last_region_right_px);
                                    float sx_left = sx_left_opt.value_or(start.x);
                                    float sx_right = sx_right_opt.value_or(start.x + desired_size.x);
                                    drawList->AddLine(ImVec2(sx_left, *sy_top_inside), ImVec2(sx_right, *sy_top_inside), sep_line_col, 1.0f);
                                }
                                if(auto sy_bottom_inside = visible_pixel_y(py_bottom_inside)) {
                                    auto sx_left_opt = visible_pixel_x(grid_left_px);
                                    auto sx_right_opt = visible_pixel_x(last_region_right_px);
                                    float sx_left = sx_left_opt.value_or(start.x);
                                    float sx_right = sx_right_opt.value_or(start.x + desired_size.x);
                                    drawList->AddLine(ImVec2(sx_left, *sy_bottom_inside), ImVec2(sx_right, *sy_bottom_inside), sep_line_col, 1.0f);
                                }
                            }
                        }
                    }

                    // Draw cluster highlights (tile-space x,y,w,h)
                    auto tile_to_origin = [&](int tx, int ty){
                        const int margin_x = m_margins[0];
                        const int margin_y = m_margins[1];
                        const int region_w = m_region_size[0];
                        const int region_h = m_region_size[1];
                        const int sep_x = m_seperation[0];
                        const int sep_y = m_seperation[1];
                        int ox = margin_x + tx * (region_w + sep_x);
                        int oy = margin_y + ty * (region_h + sep_y);
                        return std::pair<int,int>(ox, oy);
                    };
                    auto draw_region_rect_tex = [&](int ox, int oy, int rw, int rh, ImU32 col_fill, ImU32 col_border){
                        const float vis_left_px = uv0.x * tex_w;
                        const float vis_right_px = uv1.x * tex_w;
                        const float vis_top_px = uv0.y * tex_h;
                        const float vis_bottom_px = uv1.y * tex_h;
                        int end_x = ox + rw;
                        int end_y = oy + rh;
                        if(end_x > vis_left_px && ox < vis_right_px && end_y > vis_top_px && oy < vis_bottom_px) {
                            float draw_left_px = std::max<float>(ox, vis_left_px);
                            float draw_right_px = std::min<float>(end_x, vis_right_px);
                            float draw_top_px = std::max<float>(oy, vis_top_px);
                            float draw_bottom_px = std::min<float>(end_y, vis_bottom_px);
                            float rel_left = (draw_left_px / tex_w - uv0.x) / uv_span_x;
                            float rel_right = (draw_right_px / tex_w - uv0.x) / uv_span_x;
                            float rel_top = (draw_top_px / tex_h - uv0.y) / uv_span_y;
                            float rel_bottom = (draw_bottom_px / tex_h - uv0.y) / uv_span_y;
                            ImVec2 rect_min{ start.x + rel_left * desired_size.x, start.y + rel_top * desired_size.y };
                            ImVec2 rect_max{ start.x + rel_right * desired_size.x, start.y + rel_bottom * desired_size.y };
                            drawList->AddRectFilled(rect_min, rect_max, col_fill);
                            drawList->AddRect(rect_min, rect_max, col_border, 0.0f, 0, 2.0f);
                        }
                    };
                    auto draw_cluster = [&](const cluster& c, ImU32 col_fill = IM_COL32(0, 255, 255, 40), ImU32 col_border = IM_COL32(0, 255, 255, 255)){
                        const int region_w = m_region_size[0];
                        const int region_h = m_region_size[1];
                        const int sep_x = m_seperation[0];
                        const int sep_y = m_seperation[1];
                        auto [ox, oy] = tile_to_origin(c.x, c.y);
                        int rw = c.w * region_w + (c.w - 1) * sep_x;
                        int rh = c.h * region_h + (c.h - 1) * sep_y;
                        draw_region_rect_tex(ox, oy, rw, rh, col_fill, col_border);
                    };
                    // Draw existing cluster regions in a different color.
                    for(const auto& [clust, name] : m_region_names) {
                        bool is_active = m_active_drag_cluster && 
                                        m_active_drag_cluster->x == clust.x && 
                                        m_active_drag_cluster->y == clust.y &&
                                        m_active_drag_cluster->w == clust.w && 
                                        m_active_drag_cluster->h == clust.h;
                        if(is_active) {
                            draw_cluster(clust, IM_COL32(0, 255, 255, 60), IM_COL32(0, 255, 255, 255));
                        } else {
                            draw_cluster(clust, IM_COL32(255, 255, 0, 40), IM_COL32(255, 255, 0, 255));
                        }
                    }
                    // Draw active drag cluster if it's not already in m_region_names
                    if(m_active_drag_cluster) {
                        bool found = false;
                        for(const auto& [clust, name] : m_region_names) {
                            if(m_active_drag_cluster->x == clust.x && 
                                m_active_drag_cluster->y == clust.y &&
                                m_active_drag_cluster->w == clust.w && 
                                m_active_drag_cluster->h == clust.h) {
                                found = true;
                                break;
                            }
                        }
                        if(!found) {
                            draw_cluster(*m_active_drag_cluster, IM_COL32(0, 255, 255, 60), IM_COL32(0, 255, 255, 255));
                        }
                    }
                }
            }

            ImGui::EndChild();
        }
        ImGui::End();
    }

    void texture_editor::animationSelector(int selected_texture)
    {
        ImGui::Begin("Animation Editor");
        if(selected_texture != m_texture_selected) {
            // we selected something different so load and display.
            m_loaded_texture = core::application::get().getGraphics().createTexture(m_selected_file, false);
            // Clearing the texture scale factor forces it to be re-calculated,
            // so the texture will display nicely when changed.
            m_texture_scale = 0.0f;

            m_animation_name.clear();
            m_animations.clear();

            m_preview_index = 0;
            m_preview_accum = 0.0f;
            m_preview_use_active = false;
            m_preview_selected_name.clear();
        }

        auto uvs_reset = m_icons->getUVs("reload_button");
        if(ImGui::ImageButton("Reset Zoom##Anim", 
            m_icons->id(), 
            ImVec2{ static_cast<float>(uvs_reset.size.x), static_cast<float>(uvs_reset.size.y) }, 
            ImVec2{ uvs_reset.u0, uvs_reset.v0 }, 
            ImVec2{ uvs_reset.u1, uvs_reset.v1 })
        ) {
            spdlog::info("Reset texture and reload");
            m_texture_scale = 0;
        }
        ImGui::SetItemTooltip("Reset Zoom");
        ImGui::SameLine();
        auto uvs_plus = m_icons->getUVs("plus-circle");
        if(ImGui::ImageButton("ZoomIn##Anim", 
            m_icons->id(), 
            ImVec2{ static_cast<float>(uvs_plus.size.x), static_cast<float>(uvs_plus.size.y) }, 
            ImVec2{ uvs_plus.u0, uvs_plus.v0 }, 
            ImVec2{ uvs_plus.u1, uvs_plus.v1 })
        ) {
            m_texture_scale *= 1.1f;
            if(m_texture_scale >= 10.0f) {
                m_texture_scale = 10.0f;
            }
        }
        ImGui::SetItemTooltip("Zoom in");
        ImGui::SameLine();

        auto uvs_minus = m_icons->getUVs("minus-circle");
        if(ImGui::ImageButton("ZoomOut##Anim", 
            m_icons->id(), 
            ImVec2{ static_cast<float>(uvs_minus.size.x), static_cast<float>(uvs_minus.size.y) }, 
            ImVec2{ uvs_minus.u0, uvs_minus.v0 }, 
            ImVec2{ uvs_minus.u1, uvs_minus.v1 })
        ) {
            m_texture_scale /= 1.1f;
            if(m_texture_scale < 0.5f) {
                m_texture_scale = 0.5f;
            }
        }
        ImGui::SetItemTooltip("Zoom out");

        if(m_loaded_texture) {
            if(ImGui::BeginChild("LoadedTexture##Anim")) {
                if(m_cluster_editor_active) {
                    // Reset the current drag cluster and region name so it isn't drawn.
                    m_active_drag_cluster.reset();
                    m_region_name.clear();
                }
                m_animation_editor_active = true;
                m_cluster_editor_active = false;

                ImVec2 start{ ImGui::GetCursorScreenPos() };

                const ImVec2 avail = ImGui::GetContentRegionAvail();
                const float tex_w = m_loaded_texture->width<float>();
                const float tex_h = m_loaded_texture->height<float>();
                // Aspect ratio if needed later for optional centering logic.
                // (Currently not used directly; kept commented for clarity.)
                // const float tex_aspect = tex_w / tex_h;
                // Fit scale (scale that makes texture fit inside available region preserving aspect).
                const float fit_scale = std::min(avail.x / tex_w, avail.y / tex_h);
                if(core::are_equal(m_texture_scale, 0.0f) || m_texture_scale < 0.0f) {
                    // Treat m_texture_scale as relative (1.0 == fit).
                    m_texture_scale = 1.0f;
                }
                // Display scale is fit_scale * relative zoom factor.
                const float display_scale = fit_scale * m_texture_scale;
                
                // Compute desired size and check for vertical cropping.
                const auto scale_result = computeDesiredSize(avail, tex_w, tex_h, display_scale);
                const ImVec2 desired_size = scale_result.desired_size;
                
                // Compute UV window with cropping applied.
                const auto uv_window = computeUVWindow(scale_result.vertical_crop, 
                                                        scale_result.full_zoom_height, desired_size);
                
                // Update pan offsets to keep UV window in bounds.
                updatePanOffsets(uv_window.uv_width, uv_window.uv_height);
                
                // We disable frame padding to make the image button not have a button highlight border.
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
                ImGui::PushStyleColor(ImGuiCol_Button, 
                    ImVec4(m_texture_bkgnd_color[0], m_texture_bkgnd_color[1], m_texture_bkgnd_color[2], m_texture_bkgnd_color[3])
                );
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, 
                    ImVec4(m_texture_bkgnd_color[0], m_texture_bkgnd_color[1], m_texture_bkgnd_color[2], m_texture_bkgnd_color[3])
                );
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, 
                    ImVec4(m_texture_active_color[0], m_texture_active_color[1], m_texture_active_color[2], m_texture_active_color[3])
                );

                const ImVec2 uv0 = uv_window.uv0;
                const ImVec2 uv1 = uv_window.uv1;
                //ImGui::SetCursorScreenPos(start);
                ImGui::ImageButton("##LoadedTextureAnim", m_loaded_texture->id(), desired_size, uv0, uv1);
                
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
                ImGui::PopStyleVar();

                const bool isHovered = ImGui::IsItemHovered();

                ImGuiIO& io = ImGui::GetIO();
                // Store selected region coordinates on left-click when region size is set.
                // (This code is now handled by the drag selection logic below)
                if(false && m_region_size[0] > 0 && m_region_size[1] > 0 && ImGui::IsItemClicked(ImGuiMouseButton_Left) && isHovered) {
                    m_animation_name.clear();
                }
                // Drag-select clusters in tile space
                if(isHovered && m_region_size[0] > 0 && m_region_size[1] > 0) {
                    const float uv_span_x = uv1.x - uv0.x;
                    const float uv_span_y = uv1.y - uv0.y;
                    auto mouse_to_tex = [&](ImVec2 mouse_rel){
                        const float uv_mouse_x = uv0.x + (mouse_rel.x / desired_size.x) * uv_span_x;
                        const float uv_mouse_y = uv0.y + (mouse_rel.y / desired_size.y) * uv_span_y;
                        return ImVec2{ uv_mouse_x * tex_w, uv_mouse_y * tex_h };
                    };
                    auto tex_to_tile = [&](float tx, float ty)->std::optional<std::pair<int,int>>{
                        const int margin_x = m_margins[0];
                        const int margin_y = m_margins[1];
                        const int region_w = m_region_size[0];
                        const int region_h = m_region_size[1];
                        const int sep_x = m_seperation[0];
                        const int sep_y = m_seperation[1];
                        if(tx < margin_x || ty < margin_y) {
                            return std::nullopt;
                        }
                        const int idx_x = static_cast<int>(std::floor((tx - margin_x) / (region_w + sep_x)));
                        const int idx_y = static_cast<int>(std::floor((ty - margin_y) / (region_h + sep_y)));
                        // compute origin and ensure point lies inside tile (not separation)
                        const int origin_x = margin_x + idx_x * (region_w + sep_x);
                        const int origin_y = margin_y + idx_y * (region_h + sep_y);
                        if(tx >= origin_x && tx < origin_x + region_w && ty >= origin_y && ty < origin_y + region_h) {
                            return std::make_pair(idx_x, idx_y);
                        }
                        return std::nullopt;
                    };

                    if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        const ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel{ mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const ImVec2 texp = mouse_to_tex(mouse_rel);
                        if(auto tile = tex_to_tile(texp.x, texp.y)) {
                            // Start drag for single or multi-tile selection
                            m_is_dragging = true;
                            m_drag_start_tile = *tile;
                            m_active_drag_cluster = cluster{tile->first, tile->second, 1, 1};
                        }
                    } else if(m_is_dragging && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                        const ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel{ mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const ImVec2 texp = mouse_to_tex(mouse_rel);
                        if(auto tile = tex_to_tile(texp.x, texp.y)) {
                            int x0 = m_drag_start_tile.first;
                            int y0 = m_drag_start_tile.second;
                            int x1 = tile->first;
                            int y1 = tile->second;
                            int cx = std::min(x0, x1);
                            int cy = std::min(y0, y1);
                            int cw = std::abs(x1 - x0) + 1;
                            int ch = std::abs(y1 - y0) + 1;
                            m_active_drag_cluster = cluster{ cx, cy, cw, ch };
                        }
                    } else if(m_is_dragging && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
                        // Finish drag - add all tiles in dragged area to active list
                        m_is_dragging = false;
                        if(m_active_drag_cluster.has_value()) {
                            const auto& clust = *m_active_drag_cluster;
                            // Add each tile in the cluster to active frames if not already present
                            for(int cy = clust.y; cy < clust.y + clust.h; ++cy) {
                                for(int cx = clust.x; cx < clust.x + clust.w; ++cx) {
                                    cluster tile{cx, cy, 1, 1};
                                    bool already_exists = false;
                                    for(const auto& frame : m_active_animation_frames) {
                                        if(frame.x == tile.x && frame.y == tile.y && 
                                           frame.w == tile.w && frame.h == tile.h) {
                                            already_exists = true;
                                            break;
                                        }
                                    }
                                    if(!already_exists) {
                                        m_active_animation_frames.push_back(tile);
                                    }
                                }
                            }
                            spdlog::debug("Drag complete: {} frames in animation", m_active_animation_frames.size());
                        }
                        m_active_drag_cluster.reset();
                    } else if(ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                        // Right-click to remove tile from active animation frames
                        const ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel{ mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const ImVec2 texp = mouse_to_tex(mouse_rel);
                        if(auto tile = tex_to_tile(texp.x, texp.y)) {
                            cluster target{tile->first, tile->second, 1, 1};
                            auto it = std::find_if(m_active_animation_frames.begin(), m_active_animation_frames.end(),
                                [&target](const cluster& c) {
                                    return c.x == target.x && c.y == target.y && c.w == target.w && c.h == target.h;
                                });
                            if(it != m_active_animation_frames.end()) {
                                spdlog::debug("Remove tile {}x{} from animation frames", tile->first, tile->second);
                                m_active_animation_frames.erase(it);
                            }
                        }
                    }
                }
                if (m_is_dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
                    m_is_dragging = false;
                if(isHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle) && m_texture_scale > 1.0f) {
                    // Panning only meaningful when zoomed in (cropped view).
                    const float uv_range_x = uv1.x - uv0.x; // == uv_width when zoomed
                    const float uv_range_y = uv1.y - uv0.y;
                    m_dx -= io.MouseDelta.x * uv_range_x / desired_size.x;
                    m_dy -= io.MouseDelta.y * uv_range_y / desired_size.y;
                    m_dx = std::clamp(m_dx, 0.0f, 1.0f - uv_range_x);
                    m_dy = std::clamp(m_dy, 0.0f, 1.0f - uv_range_y);
                }

                if(isHovered && io.MouseWheel != 0.0f && ImGui::IsKeyDown(ImGuiKey_LeftCtrl)) {
                    const float zoom_factor = (io.MouseWheel > 0) ? 1.1f : 0.9f;
                    const float new_rel_scale = std::clamp(m_texture_scale * zoom_factor, 0.1f, 32.0f);
                    // Keep mouse position stable when zooming in/out (only when zoom > 1).
                    if(m_texture_scale > 1.0f || new_rel_scale > 1.0f) {
                        ImVec2 mouse_pos = ImGui::GetMousePos();
                        ImVec2 mouse_rel = { mouse_pos.x - start.x, mouse_pos.y - start.y };
                        mouse_rel.x = std::clamp(mouse_rel.x, 0.0f, desired_size.x);
                        mouse_rel.y = std::clamp(mouse_rel.y, 0.0f, desired_size.y);
                        const float prev_uv_width = 1.0f / std::max(m_texture_scale, 1.0f);
                        const float prev_uv_height = 1.0f / std::max(m_texture_scale, 1.0f);
                        const float prev_uv0_x = (m_texture_scale <= 1.0f) ? 0.0f : m_dx;
                        const float prev_uv0_y = (m_texture_scale <= 1.0f) ? 0.0f : m_dy;
                        const float prev_uv1_x = prev_uv0_x + prev_uv_width;
                        const float prev_uv1_y = prev_uv0_y + prev_uv_height;
                        // UV under mouse before zoom.
                        const float uv_mouse_x = prev_uv0_x + (mouse_rel.x / desired_size.x) * (prev_uv1_x - prev_uv0_x);
                        const float uv_mouse_y = prev_uv0_y + (mouse_rel.y / desired_size.y) * (prev_uv1_y - prev_uv0_y);
                        // New window size.
                        const float new_uv_width = 1.0f / std::max(new_rel_scale, 1.0f);
                        const float new_uv_height = 1.0f / std::max(new_rel_scale, 1.0f);
                        // Position new window so mouse UV stays fixed.
                        float new_uv0_x = uv_mouse_x - (mouse_rel.x / desired_size.x) * new_uv_width;
                        float new_uv0_y = uv_mouse_y - (mouse_rel.y / desired_size.y) * new_uv_height;
                        new_uv0_x = std::clamp(new_uv0_x, 0.0f, 1.0f - new_uv_width);
                        new_uv0_y = std::clamp(new_uv0_y, 0.0f, 1.0f - new_uv_height);
                        m_dx = (new_rel_scale <= 1.0f) ? 0.0f : new_uv0_x;
                        m_dy = (new_rel_scale <= 1.0f) ? 0.0f : new_uv0_y;
                    }
                    m_texture_scale = new_rel_scale;
                }

                ImDrawList* drawList = ImGui::GetWindowDrawList();

                if(m_region_size[0] > 0 && m_region_size[1] > 0) {
                    // Revised grid drawing with consistent margins and outer border under zoom/pan.
                    const float uv_span_x = uv1.x - uv0.x; // visible UV width
                    const float uv_span_y = uv1.y - uv0.y; // visible UV height

                    // Helper lambdas to map texture pixel -> screen (returns position even if slightly outside visible)
                    auto visible_pixel_x = [&](float px)->std::optional<float> {
                        const float rel = (px / tex_w - uv0.x) / uv_span_x;
                        const float sx = start.x + rel * desired_size.x;
                        // Allow small margin outside visible area to handle floating point edge cases
                        if(sx < start.x - 2.0f || sx > start.x + desired_size.x + 2.0f) {
                            return std::nullopt;
                        }
                        return sx;
                    };
                    auto visible_pixel_y = [&](float py)->std::optional<float> {
                        const float rel = (py / tex_h - uv0.y) / uv_span_y;
                        const float sy = start.y + rel * desired_size.y;
                        if(sy < start.y - 2.0f || sy > start.y + desired_size.y + 2.0f) {
                            return std::nullopt;
                        }
                        return sy;
                    };

                    // Determine number of regions that fit horizontally/vertically starting at margins.
                    const int margin_x = m_margins[0];
                    const int margin_y = m_margins[1];
                    const int region_w = m_region_size[0];
                    const int region_h = m_region_size[1];
                    const int sep_x = m_seperation[0];
                    const int sep_y = m_seperation[1];

                    int regions_x = 0; 
                    {
                        int cursor = margin_x;
                        // Count regions ensuring space for trailing right margin (tex_w - margin_x)
                        while(cursor + region_w <= static_cast<int>(tex_w) - margin_x) {
                            ++regions_x;
                            cursor += region_w + sep_x;
                        }
                    }

                    int regions_y = 0;
                    {
                        int cursor = margin_y;
                        while(cursor + region_h <= static_cast<int>(tex_h) - margin_y) {
                            ++regions_y;
                            cursor += region_h + sep_y;
                        }
                    }

                    if(regions_x > 0 && regions_y > 0) {
                        const float grid_left_px = static_cast<float>(margin_x);
                        const float grid_top_px = static_cast<float>(margin_y);
                        // Far edge of last region (may be < right border if regions do not fill space exactly)
                        const float last_region_right_px = grid_left_px + regions_x * region_w + (regions_x - 1) * sep_x;
                        const float last_region_bottom_px = grid_top_px + regions_y * region_h + (regions_y - 1) * sep_y;
                        // Outer borders (symmetric margins)
                        const float grid_right_border_px = static_cast<float>(tex_w - margin_x);
                        const float grid_bottom_border_px = static_cast<float>(tex_h - margin_y);

                        // Desaturate areas outside margins (left/top/right/bottom) within visible window.
                        auto to_screen_x = [&](float tex_px){
                            float rel = (tex_px / tex_w - uv0.x) / uv_span_x;
                            return start.x + rel * desired_size.x;
                        };
                        auto to_screen_y = [&](float tex_py){
                            float rel = (tex_py / tex_h - uv0.y) / uv_span_y;
                            return start.y + rel * desired_size.y;
                        };
                        const ImU32 shade_col = IM_COL32(0, 0, 0, 128);
                        // Left margin shade
                        if(margin_x > 0) {
                            const float sx0 = to_screen_x(uv0.x * tex_w);
                            const float sx1 = to_screen_x(grid_left_px);
                            const float sy0 = to_screen_y(uv0.y * tex_h);
                            const float sy1 = to_screen_y(grid_bottom_border_px);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }
                        // Top margin shade
                        if(margin_y > 0) {
                            const float sx0 = to_screen_x(grid_left_px);
                            const float sx1 = to_screen_x(grid_right_border_px);
                            const float sy0 = to_screen_y(uv0.y * tex_h);
                            const float sy1 = to_screen_y(grid_top_px);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }
                        // Right margin shade
                        if(margin_x > 0) {
                            const float sx0 = to_screen_x(grid_right_border_px);
                            const float sx1 = to_screen_x(uv1.x * tex_w);
                            const float sy0 = to_screen_y(uv0.y * tex_h);
                            const float sy1 = to_screen_y(grid_bottom_border_px);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }
                        // Bottom margin shade
                        if(margin_y > 0) {
                            const float sx0 = to_screen_x(grid_left_px);
                            const float sx1 = to_screen_x(grid_right_border_px);
                            const float sy0 = to_screen_y(grid_bottom_border_px);
                            const float sy1 = to_screen_y(uv1.y * tex_h);
                            drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                        }

                        // Draw vertical lines (tile outer edges). Skip interior edges when separation > 0
                        for(int i = 0; i <= regions_x; ++i) {
                            if(sep_x > 0 && i > 0 && i < regions_x) {
                                continue; // interior boundaries handled by inset lines
                            }
                            float px = grid_left_px + i * (region_w + sep_x);
                            if(i == regions_x) {
                                px = last_region_right_px; // far edge of last region
                            }
                            auto sx_opt = visible_pixel_x(px);
                            if(!sx_opt) {
                                continue;
                            }
                            // Line spans from grid top to bottom, clamp to visible area
                            auto sy_top_opt = visible_pixel_y(grid_top_px);
                            auto sy_bottom_opt = visible_pixel_y(last_region_bottom_px);
                            float sy_top = sy_top_opt.value_or(start.y);
                            float sy_bottom = sy_bottom_opt.value_or(start.y + desired_size.y);
                            drawList->AddLine({ *sx_opt, sy_top }, { *sx_opt, sy_bottom }, 0xffffffff, 1.0f);
                        }

                        // Draw horizontal lines (tile outer edges). Skip interior edges when separation > 0
                        for(int j = 0; j <= regions_y; ++j) {
                            if(sep_y > 0 && j > 0 && j < regions_y) {
                                continue; // interior boundaries handled by inset lines
                            }
                            float py = grid_top_px + j * (region_h + sep_y);
                            if(j == regions_y) {
                                py = last_region_bottom_px;
                            }
                            auto sy_opt = visible_pixel_y(py);
                            if(!sy_opt) {
                                continue;
                            }
                            // Line spans from grid left to right, clamp to visible area
                            auto sx_left_opt = visible_pixel_x(grid_left_px);
                            auto sx_right_opt = visible_pixel_x(last_region_right_px);
                            float sx_left = sx_left_opt.value_or(start.x);
                            float sx_right = sx_right_opt.value_or(start.x + desired_size.x);
                            drawList->AddLine({ sx_left, *sy_opt }, { sx_right, *sy_opt }, 0xffffffff, 1.0f);
                        }

                        // Shade separation areas (vertical gaps between regions)
                        if(sep_x > 0) {
                            for(int i = 0; i < regions_x - 1; ++i) {
                                float gap_start_px = grid_left_px + i * (region_w + sep_x) + region_w;
                                float gap_end_px = gap_start_px + sep_x;
                                float sx0 = to_screen_x(gap_start_px);
                                float sx1 = to_screen_x(gap_end_px);
                                float sy0 = to_screen_y(grid_top_px);
                                float sy1 = to_screen_y(last_region_bottom_px);
                                drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                            }
                        }
                        // Shade separation areas (horizontal gaps between regions)
                        if(sep_y > 0) {
                            for(int j = 0; j < regions_y - 1; ++j) {
                                float gap_start_py = grid_top_px + j * (region_h + sep_y) + region_h;
                                float gap_end_py = gap_start_py + sep_y;
                                float sx0 = to_screen_x(grid_left_px);
                                float sx1 = to_screen_x(last_region_right_px);
                                float sy0 = to_screen_y(gap_start_py);
                                float sy1 = to_screen_y(gap_end_py);
                                drawList->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx1, sy1), shade_col);
                            }
                        }

                        // Interior separation gridlines (drawn just inside tiles adjacent to separation gaps)
                        if(region_w > 0 && sep_x > 0) {
                            const ImU32 sep_line_col = IM_COL32(255, 255, 255, 200);
                            for(int i = 0; i < regions_x - 1; ++i) {
                                float left_origin_px = grid_left_px + i * (region_w + sep_x);
                                float right_origin_px = left_origin_px + region_w + sep_x;
                                float px_left_inside = left_origin_px + region_w;
                                float px_right_inside = right_origin_px;
                                if(auto sx_left_inside = visible_pixel_x(px_left_inside)) {
                                    auto sy_top_opt = visible_pixel_y(grid_top_px);
                                    auto sy_bottom_opt = visible_pixel_y(last_region_bottom_px);
                                    float sy_top = sy_top_opt.value_or(start.y);
                                    float sy_bottom = sy_bottom_opt.value_or(start.y + desired_size.y);
                                    drawList->AddLine(ImVec2(*sx_left_inside, sy_top), ImVec2(*sx_left_inside, sy_bottom), sep_line_col, 1.0f);
                                }
                                if(auto sx_right_inside = visible_pixel_x(px_right_inside)) {
                                    auto sy_top_opt = visible_pixel_y(grid_top_px);
                                    auto sy_bottom_opt = visible_pixel_y(last_region_bottom_px);
                                    float sy_top = sy_top_opt.value_or(start.y);
                                    float sy_bottom = sy_bottom_opt.value_or(start.y + desired_size.y);
                                    drawList->AddLine(ImVec2(*sx_right_inside, sy_top), ImVec2(*sx_right_inside, sy_bottom), sep_line_col, 1.0f);
                                }
                            }
                        }
                        if(region_h > 0 && sep_y > 0) {
                            const ImU32 sep_line_col = IM_COL32(255, 255, 255, 200);
                            for(int j = 0; j < regions_y - 1; ++j) {
                                float top_origin_py = grid_top_px + j * (region_h + sep_y);
                                float bottom_origin_py = top_origin_py + region_h + sep_y;
                                float py_top_inside = top_origin_py + region_h;
                                float py_bottom_inside = bottom_origin_py;
                                if(auto sy_top_inside = visible_pixel_y(py_top_inside)) {
                                    auto sx_left_opt = visible_pixel_x(grid_left_px);
                                    auto sx_right_opt = visible_pixel_x(last_region_right_px);
                                    float sx_left = sx_left_opt.value_or(start.x);
                                    float sx_right = sx_right_opt.value_or(start.x + desired_size.x);
                                    drawList->AddLine(ImVec2(sx_left, *sy_top_inside), ImVec2(sx_right, *sy_top_inside), sep_line_col, 1.0f);
                                }
                                if(auto sy_bottom_inside = visible_pixel_y(py_bottom_inside)) {
                                    auto sx_left_opt = visible_pixel_x(grid_left_px);
                                    auto sx_right_opt = visible_pixel_x(last_region_right_px);
                                    float sx_left = sx_left_opt.value_or(start.x);
                                    float sx_right = sx_right_opt.value_or(start.x + desired_size.x);
                                    drawList->AddLine(ImVec2(sx_left, *sy_bottom_inside), ImVec2(sx_right, *sy_bottom_inside), sep_line_col, 1.0f);
                                }
                            }
                        }
                    }

                    // Draw cluster highlights (tile-space x,y,w,h)
                    auto tile_to_origin = [&](int tx, int ty){
                        const int margin_x = m_margins[0];
                        const int margin_y = m_margins[1];
                        const int region_w = m_region_size[0];
                        const int region_h = m_region_size[1];
                        const int sep_x = m_seperation[0];
                        const int sep_y = m_seperation[1];
                        int ox = margin_x + tx * (region_w + sep_x);
                        int oy = margin_y + ty * (region_h + sep_y);
                        return std::pair<int,int>(ox, oy);
                    };
                    auto draw_region_rect_tex = [&](int ox, int oy, int rw, int rh, ImU32 col_fill, ImU32 col_border){
                        const float vis_left_px = uv0.x * tex_w;
                        const float vis_right_px = uv1.x * tex_w;
                        const float vis_top_px = uv0.y * tex_h;
                        const float vis_bottom_px = uv1.y * tex_h;
                        int end_x = ox + rw;
                        int end_y = oy + rh;
                        if(end_x > vis_left_px && ox < vis_right_px && end_y > vis_top_px && oy < vis_bottom_px) {
                            float draw_left_px = std::max<float>(ox, vis_left_px);
                            float draw_right_px = std::min<float>(end_x, vis_right_px);
                            float draw_top_px = std::max<float>(oy, vis_top_px);
                            float draw_bottom_px = std::min<float>(end_y, vis_bottom_px);
                            float rel_left = (draw_left_px / tex_w - uv0.x) / uv_span_x;
                            float rel_right = (draw_right_px / tex_w - uv0.x) / uv_span_x;
                            float rel_top = (draw_top_px / tex_h - uv0.y) / uv_span_y;
                            float rel_bottom = (draw_bottom_px / tex_h - uv0.y) / uv_span_y;
                            ImVec2 rect_min{ start.x + rel_left * desired_size.x, start.y + rel_top * desired_size.y };
                            ImVec2 rect_max{ start.x + rel_right * desired_size.x, start.y + rel_bottom * desired_size.y };
                            drawList->AddRectFilled(rect_min, rect_max, col_fill);
                            drawList->AddRect(rect_min, rect_max, col_border, 0.0f, 0, 2.0f);
                        }
                    };
                    auto draw_cluster = [&](const cluster& c, ImU32 col_fill = IM_COL32(0, 255, 255, 40), ImU32 col_border = IM_COL32(0, 255, 255, 255)){
                        const int region_w = m_region_size[0];
                        const int region_h = m_region_size[1];
                        const int sep_x = m_seperation[0];
                        const int sep_y = m_seperation[1];
                        auto [ox, oy] = tile_to_origin(c.x, c.y);
                        int rw = c.w * region_w + (c.w - 1) * sep_x;
                        int rh = c.h * region_h + (c.h - 1) * sep_y;
                        draw_region_rect_tex(ox, oy, rw, rh, col_fill, col_border);
                    };
                    
                    // Helper to convert texture pixels to screen coordinates
                    auto to_screen_x = [&](float tex_px){
                        float rel = (tex_px / tex_w - uv0.x) / uv_span_x;
                        return start.x + rel * desired_size.x;
                    };
                    auto to_screen_y = [&](float tex_py){
                        float rel = (tex_py / tex_h - uv0.y) / uv_span_y;
                        return start.y + rel * desired_size.y;
                    };

                    // Draw animation frames with cyan highlighting and frame numbers
                    int frame_num = 0;
                    for(const auto& frame : m_active_animation_frames) {
                        ++frame_num;
                        draw_cluster(frame, IM_COL32(0, 255, 255, 60), IM_COL32(0, 255, 255, 255));
                        
                        // Draw frame number near the top-left of the tile
                        auto [ox, oy] = tile_to_origin(frame.x, frame.y);
                        
                        // Convert top-left to screen coordinates
                        float screen_x = to_screen_x(static_cast<float>(ox));
                        float screen_y = to_screen_y(static_cast<float>(oy));
                        
                        // Draw number
                        std::string num_str = std::to_string(frame_num);
                        // Small padding inset so the text isn't flush to the corner.
                        // Use a fixed few pixels in screen space which scales naturally with zoom.
                        const float pad = 3.0f;
                        ImVec2 text_pos{screen_x + pad, screen_y + pad};
                        // Draw black outline by rendering text around the target position
                        const ImU32 outline_col = IM_COL32(0, 0, 0, 255);
                        drawList->AddText(ImVec2(text_pos.x - 1.0f, text_pos.y), outline_col, num_str.c_str());
                        drawList->AddText(ImVec2(text_pos.x + 1.0f, text_pos.y), outline_col, num_str.c_str());
                        drawList->AddText(ImVec2(text_pos.x, text_pos.y - 1.0f), outline_col, num_str.c_str());
                        drawList->AddText(ImVec2(text_pos.x, text_pos.y + 1.0f), outline_col, num_str.c_str());
                        // Foreground white text on top
                        drawList->AddText(text_pos, IM_COL32(255, 255, 255, 255), num_str.c_str());
                    }

                    // Draw active drag cluster if dragging
                    if(m_active_drag_cluster && m_is_dragging) {
                        bool found = false;
                        for(const auto& [clust, name] : m_region_names) {
                            if(m_active_drag_cluster->x == clust.x && 
                                m_active_drag_cluster->y == clust.y &&
                                m_active_drag_cluster->w == clust.w && 
                                m_active_drag_cluster->h == clust.h) {
                                found = true;
                                break;
                            }
                        }
                        if(!found) {
                            draw_cluster(*m_active_drag_cluster, IM_COL32(0, 255, 255, 60), IM_COL32(0, 255, 255, 255));
                        }
                    }
                }

            }
            ImGui::EndChild();
        }
        ImGui::End();
    }

    void texture_editor::onRender()
    {
        if(shown()) {
            const int selected_index = m_texture_selected;

            SelectImage();

            clusterSelector(selected_index);

            animationSelector(selected_index);

            ImGui::Begin("Slices");
            SaveLoadDialog();

            if(ImGui::CollapsingHeader("Texture Slicing")) {
                ImGui::ColorEdit4("Texture Background Color", m_texture_bkgnd_color.data());
                ImGui::ColorEdit4("Texture Active Color", m_texture_active_color.data());

                if(ImGui::BeginTable("##GridLines", 3)) {

                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed);
                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);

                    IntSliderWithArrows("Margin", 0, 128, m_margins);
                    IntSliderWithArrows("Seperation", 0, 128, m_seperation);
                    IntSliderWithArrows("Region Size", 0, 128, m_region_size);

                    ImGui::EndTable();
                }
            }

            ImGui::Separator();
            if(ImGui::CollapsingHeader("Texture Parameters")) {
                // min/mag settings.
                // clamp/wrap
                // swizzle
                // border color
                // lod-bias
                const char* const minification[] = { "nearest", "linear", "nearest-mipmap-nearest", "nearest-mipmap-linear", "linear-mipmap-linear" };
                tr::texture::minmag_param minf = m_loaded_texture ? m_loaded_texture->minFilter() : tr::texture::minmag_param::nearest;
                if(ImGui::BeginCombo("##Minification", minification[static_cast<size_t>(minf)], ImGuiComboFlags_None)) {
                    for(size_t n = 0; n < IM_ARRAYSIZE(minification); n++) {
                        const bool is_selected = (static_cast<size_t>(minf) == n); 
                        if(ImGui::Selectable(minification[n], is_selected)) {
                            // Set texture minification setting
                            if(m_loaded_texture) {
                                m_loaded_texture->setMinFilter(static_cast<tr::texture::minmag_param>(n));
                            } else {
                                spdlog::error("No texture loaded to set min filter on.");
                            }
                        }
                        if(is_selected) {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }

                const char* const magnification[] = { "nearest", "linear" };
                tr::texture::minmag_param magf = m_loaded_texture ? m_loaded_texture->magFilter() : tr::texture::minmag_param::nearest;
                if(ImGui::BeginCombo("##Magnification", magnification[static_cast<size_t>(magf)], ImGuiComboFlags_None)) {
                    for(size_t n = 0; n < IM_ARRAYSIZE(magnification); n++) {
                        const bool is_selected = (static_cast<size_t>(magf) == n); 
                        if(ImGui::Selectable(magnification[n], is_selected)) {
                            // Set texture magnification setting
                            if(m_loaded_texture) {
                                m_loaded_texture->setMagFilter(static_cast<tr::texture::minmag_param>(n));
                            } else {
                                spdlog::error("No texture loaded to set mag filter on.");
                            }
                        }
                        if(is_selected) {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }

                const char* const wrap[] = { "clamp-to-edge", "clamp-to-border", "mirror_clamp-to-edge", "repeat", "mirrored-repeat" };
                tr::texture::wrap_param swrap = m_loaded_texture ? m_loaded_texture->sWrap() : tr::texture::wrap_param::repeat;
                if(ImGui::BeginCombo("##wrap-s", wrap[static_cast<size_t>(swrap)], ImGuiComboFlags_None)) {
                    for(size_t n = 0; n < IM_ARRAYSIZE(wrap); n++) {
                        const bool is_selected = (static_cast<size_t>(swrap) == n); 
                        if(ImGui::Selectable(wrap[n], is_selected)) {
                            // Set texture wrapping s setting
                            if(m_loaded_texture) {
                                m_loaded_texture->setSWrap(static_cast<tr::texture::wrap_param>(n));
                            } else {
                                spdlog::error("No texture loaded to set s-wrapping on.");
                            }
                        }
                        if(is_selected) {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }

                tr::texture::wrap_param twrap = m_loaded_texture ? m_loaded_texture->tWrap() : tr::texture::wrap_param::repeat;
                if(ImGui::BeginCombo("##wrap-t", wrap[static_cast<size_t>(twrap)], ImGuiComboFlags_None)) {
                    for(size_t n = 0; n < IM_ARRAYSIZE(wrap); n++) {
                        const bool is_selected = (static_cast<size_t>(twrap) == n); 
                        if(ImGui::Selectable(wrap[n], is_selected)) {
                            // Set texture wrapping t setting
                            if(m_loaded_texture) {
                                m_loaded_texture->setTWrap(static_cast<tr::texture::wrap_param>(n));
                            } else {
                                spdlog::error("No texture loaded to set t-wrapping on.");
                            }
                        }
                        if(is_selected) {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }

                // XXX Need to add:
                // border color

                float lod_bias = m_loaded_texture ? m_loaded_texture->lodBias() : 0;
                if(ImGui::SliderFloat("LOD Bias", &lod_bias, -2.0f, 2.0f)) {
                    if(m_loaded_texture) {
                        m_loaded_texture->setLodBias(lod_bias);
                    }
                }

                tr::texture::swizzles swizz[4] {
                    tr::texture::swizzles::red,
                    tr::texture::swizzles::green,
                    tr::texture::swizzles::blue,
                    tr::texture::swizzles::alpha
                };
                if(m_loaded_texture) {
                    m_loaded_texture->swizzle(swizz[0], swizz[1], swizz[2], swizz[3]);
                }
                
                bool swizz_updated = false;
                swizz_updated |= SwizzleHelper("swizzle-red", swizz[0]);
                swizz_updated |= SwizzleHelper("swizzle-green", swizz[1]);
                swizz_updated |= SwizzleHelper("swizzle-blue", swizz[2]);
                swizz_updated |= SwizzleHelper("swizzle-alpha", swizz[3]);
                if(swizz_updated) {
                    if(m_loaded_texture) {
                        m_loaded_texture->setSwizzle(swizz[0], swizz[1], swizz[2], swizz[3]);
                    }
                }

                if (m_loaded_texture) {
                    bool tex_inverted{ m_loaded_texture->inverted() };
                    if (ImGui::Checkbox("Inverted on load", &tex_inverted))
                        m_loaded_texture->setInvertOnLoad(tex_inverted);
                }
            }

            ImGui::Separator();
            
            ImGuiTreeNodeFlags cluster_flags{ m_cluster_editor_active ? ImGuiTreeNodeFlags_DefaultOpen : 0 };
            if(ImGui::CollapsingHeader("Cluster Definition", cluster_flags)) {
                // Cluster controls
                if(ImGui::Button("Clear Clusters")) {
                    m_region_names.clear();
                    m_active_drag_cluster.reset();
                    m_is_dragging = false;
                }
                ImGui::Separator();
                
                // Load name for the active cluster only when explicitly selected
                // (handled in the mouse-click selection above). Avoid overwriting
                // the user's typing by reassigning every frame here.
                ImGui::InputText("Tile Name", &m_region_name, ImGuiInputTextFlags_None);
                if(ImGui::IsItemDeactivatedAfterEdit()) {
                    m_region_name.clear();
                }
                if(ImGui::IsItemEdited() && m_active_drag_cluster.has_value() && !m_region_name.empty()) {
                    auto it = m_region_names.find(m_active_drag_cluster.value());
                    if(it != m_region_names.end() 
                        && it->second != m_region_name) {
                        it->second = m_region_name;
                    } else {
                        m_region_names[m_active_drag_cluster.value()] = m_region_name;
                    }
                }
                ImGui::Separator();

                if(m_active_drag_cluster.has_value()) {
                    ImGui::Text("Selected cluster co-ordinate: (%d, %d) (%d, %d)", 
                        m_active_drag_cluster->x, m_active_drag_cluster->y, 
                        m_active_drag_cluster->w, m_active_drag_cluster->h
                    );
                } else {
                    ImGui::Text("Selected cluster co-ordinate: (none)");
                }

                ImGui::Separator();

                ImGui::Text("Cluster Count: %zu", m_region_names.size());

                ImGui::Separator();

                if(ImGui::BeginChild("##Clusters") && m_loaded_texture) {
                    if(ImGui::BeginTable("##ClusterTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Sortable)) {
                        ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed);
                        ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);

                        for(const auto& [c, name] : m_region_names) {
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            bool selected{ false };
                            if(m_active_drag_cluster.has_value() && c == m_active_drag_cluster.value()) {
                                selected = true;
                            }
                            if(ImGui::Selectable(name.c_str(), &selected, ImGuiSelectableFlags_SpanAllColumns)) {
                                m_active_drag_cluster = c;
                                m_region_name = name;
                            }
                            ImGui::TableNextColumn();
                            ImGui::Text("(%d, %d) (%d, %d)", c.x, c.y, c.w, c.h);
                            ImGui::TableNextColumn();
                            // Display small preview of cluster
                            const int pxw = c.w * 8;
                            const int pxh = c.h * 8;
                            ImVec2 cluster_preview_size{ static_cast<float>(pxw), static_cast<float>(pxh) };
                            // Scaled down to maximum of 32 pixels in either direction.
                            if (pxw > 32 || pxh > 32) {
                                const float scale{ static_cast<float>(std::max(pxw, pxh)) / 32.0f };
                                cluster_preview_size.x /= scale;
                                cluster_preview_size.y /= scale;
                            }
                            const auto tex_w = m_loaded_texture->width<float>();
                            const auto tex_h = m_loaded_texture->height<float>();
                            const float x{ static_cast<float>(c.x * (m_region_size[0] + m_seperation[0]) + m_margins[0]) / tex_w };
                            const float y{ static_cast<float>(c.y * (m_region_size[1] + m_seperation[1]) + m_margins[1]) / tex_h };
                            const float w{ static_cast<float>(c.w * m_region_size[0]) / tex_w };
                            const float h{ static_cast<float>(c.h * m_region_size[1]) / tex_h };
                            const ImVec2 cluster_preview_uv0{ x, y };
                            const ImVec2 cluster_preview_uv1{ x + w, y + h };
                            ImGui::Image(m_loaded_texture->id(), cluster_preview_size, cluster_preview_uv0, cluster_preview_uv1);
                        }

                        ImGui::EndTable();
                    }
                }
                ImGui::EndChild();
            }

            ImGui::Separator();
            
            ImGuiTreeNodeFlags animation_flags{ m_animation_editor_active ? ImGuiTreeNodeFlags_DefaultOpen : 0 };
            if(ImGui::CollapsingHeader("Animation Definition", animation_flags)) {

                if(ImGui::BeginTable("##AnimationParamTable", 2)) {
                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed);

                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    
                    ImGui::Text("Playback Speed");
                    ImGui::TableNextColumn();

                    if(ImGui::ArrowButton("##PlaybackSpeedLeft", ImGuiDir::ImGuiDir_Left)) {
                        if(--m_playback_speed <= 0.0) {
                            m_playback_speed = 0;
                        }
                    }
                    ImGui::SameLine();
                    ImGui::SliderFloat("##PlaybackSpeed", &m_playback_speed, 0.0f, playback_speed_max, "%.1f");
                    ImGui::SameLine();
                    if(ImGui::ArrowButton("##PlaybackSpeedRight", ImGuiDir::ImGuiDir_Right)) {
                        if(++m_playback_speed >= playback_speed_max) {
                            m_playback_speed = playback_speed_max;
                        }
                    }

                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("Looped");

                    ImGui::TableNextColumn();
                    ImGui::Checkbox("##LoopedAnimation", &m_looped_animation);

                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("Animation Name");
                    ImGui::TableNextColumn();
                    if (ImGui::InputText("##AnimationNameInput", &m_animation_name, ImGuiInputTextFlags_EnterReturnsTrue)) {
                        if (!m_active_animation_frames.empty() && !m_animation_name.empty()) {
                            auto& anim = m_animations[m_active_animation_frames];
                            anim.name = m_animation_name;
                            anim.frame_duration = (m_playback_speed <= 0.0f) ? 0.0f : 1.0f / m_playback_speed;
                            anim.looped = m_looped_animation;

                            m_animation_name.clear();
                            m_active_animation_frames.clear();
                            m_looped_animation = false;
                        }
                    }
                    if(ImGui::IsItemDeactivatedAfterEdit()) {
                        m_animation_name.clear();
                    }
                    if(ImGui::IsItemEdited() && !m_active_animation_frames.empty() && !m_animation_name.empty()) {
                        auto& anim = m_animations[m_active_animation_frames];
                        anim.name = m_animation_name;
                        anim.frame_duration = (m_playback_speed <= 0.0f) ? 0.0f : 1.0f / m_playback_speed;
                        anim.looped = m_looped_animation;
                    }

                    ImGui::EndTable();
                }

                // Display animations here.
                if (ImGui::BeginTable("##AnimationListTable", 2)) {
                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed);

                    for(const auto& [frames, anim] : m_animations) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        
                        ImGui::Text("%s", anim.name.c_str());
                        ImGui::TableNextColumn();

                        std::stringstream clusters;
                        for(const auto& c : frames) {
                            clusters << fmt::format(" ({}, {})", c.x, c.y);
                        }
                        ImGui::Text("%s", clusters.str().c_str());
                    };

                    ImGui::EndTable();
                }
            }

            ImGui::End();

            if(m_animation_editor_active) {
                ImGui::Begin("Animation Preview");

                // Choose source: Active Frames or a named animation
                // Build a vector of names for the combo (index 0 = Active Frames)
                std::vector<std::string> anim_names;
                anim_names.emplace_back("Active Frames");
                for(const auto& [frames, anim] : m_animations) {
                    anim_names.emplace_back(anim.name);
                }

                int current_choice = m_preview_use_active ? 0 : 0;
                if(!m_preview_use_active) {
                    // Map selected name to index in anim_names
                    for(size_t i = 1; i < anim_names.size(); ++i) {
                        if(anim_names[i] == m_preview_selected_name) { 
                            current_choice = static_cast<int>(i); 
                            break;
                        }
                    }
                }
                if(ImGui::BeginCombo("##PreviewAnimationSelect", anim_names[current_choice].c_str())) {
                    for(size_t i = 0; i < anim_names.size(); ++i) {
                        bool sel = (static_cast<int>(i) == current_choice);
                        if(ImGui::Selectable(anim_names[i].c_str(), sel)) {
                            current_choice = static_cast<int>(i);
                            if(current_choice == 0) {
                                m_preview_use_active = true;
                                m_preview_selected_name.clear();
                            } else {
                                m_preview_use_active = false;
                                m_preview_selected_name = anim_names[current_choice];
                            }
                            // Reset playback on source change
                            m_preview_index = 0;
                            m_preview_accum = 0.0f;
                        }
                        if(sel) {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }

                // Resolve frames to preview
                const cluster_list* frames_ptr = nullptr;
                if(m_preview_use_active) {
                    frames_ptr = &m_active_animation_frames;
                } else {
                    for(const auto& [frames, anim] : m_animations) {
                        if(anim.name == m_preview_selected_name) {
                            frames_ptr = &frames;
                            break;
                        }
                    }
                }

                // Playback controls and rendering
                if(frames_ptr && !frames_ptr->empty()) {
                    const auto& frames = *frames_ptr;

                    auto uvs_play = m_icons->getUVs("play_button");
                    auto uvs_pause = m_icons->getUVs("pause_button");
                    ImVec2 img_size, img_uv0, img_uv1;
                    if(!m_preview_playing) {
                        img_size = ImVec2(static_cast<float>(uvs_play.size.x), static_cast<float>(uvs_play.size.y));

                        img_uv0 = ImVec2(uvs_play.u0, uvs_play.v0);
                        img_uv1 = ImVec2(uvs_play.u1, uvs_play.v1);
                    } else {
                        img_size = ImVec2(static_cast<float>(uvs_pause.size.x), static_cast<float>(uvs_pause.size.y));

                        img_uv0 = ImVec2(uvs_pause.u0, uvs_pause.v0);
                        img_uv1 = ImVec2(uvs_pause.u1, uvs_pause.v1);
                    }
                    
                    if(ImGui::ImageButton("##AnimationPlayPauseButton", m_icons->id(), img_size, img_uv0, img_uv1)) {
                        m_preview_playing = !m_preview_playing;
                        // Reset back to first frame if at last frame and we want to restart playing.
                        if(m_preview_playing && m_preview_index == (static_cast<int>(frames.size() - 1))) {
                            m_preview_index = 0;
                        }
                    }
                    ImGui::SameLine();

                    auto uvs_step = m_icons->getUVs("step-forward");
                    if(ImGui::ImageButton("Step", 
                        m_icons->id(), 
                        ImVec2{ static_cast<float>(uvs_step.size.x), static_cast<float>(uvs_step.size.y) }, 
                        ImVec2{ uvs_step.u0, uvs_step.v0 }, 
                        ImVec2{ uvs_step.u1, uvs_step.v1 })
                    ) {
                        m_preview_accum = 0.0f;
                        if(m_preview_index + 1 < static_cast<int>(frames.size())) { 
                            ++m_preview_index;
                        } else if(m_looped_animation) { 
                            m_preview_index = 0;
                        }
                    }

                    ImGui::SameLine();

                    // Scrubber
                    int idx = std::clamp(m_preview_index, 0, static_cast<int>(frames.size()) - 1);
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(200.0f);
                    if(ImGui::SliderInt("##FrameScrubber", &idx, 0, static_cast<int>(frames.size()) - 1)) {
                        m_preview_index = idx;
                        m_preview_accum = 0.0f;
                    }
                    ImGui::SameLine();
                    ImGui::Text("Frame: %d / %d", m_preview_index + 1, static_cast<int>(frames.size()));

                    // Advance playback when playing
                    if(m_preview_playing) {
                        ImGuiIO& io = ImGui::GetIO();
                        m_preview_accum += io.DeltaTime;
                        const float seconds_per_frame = (m_playback_speed > 0.0f) ? (1.0f / m_playback_speed) : 0.0f;
                        if(seconds_per_frame > 0.0f) {
                            while(m_preview_accum >= seconds_per_frame) {
                                m_preview_accum -= seconds_per_frame;
                                if(m_preview_index + 1 < static_cast<int>(frames.size())) {
                                    ++m_preview_index;
                                } else if(m_looped_animation) {
                                    m_preview_index = 0;
                                } else {
                                    // Stop at last frame when not looping
                                    m_preview_index = static_cast<int>(frames.size()) - 1;
                                    m_preview_playing = false;
                                    break;
                                }
                            }
                        }
                    }

                    // Clamp in case frames changed
                    if(m_preview_index >= static_cast<int>(frames.size())) { 
                        m_preview_index = 0;
                    }

                    // Compute UVs for current frame and render
                    const auto& f = frames[m_preview_index];
                    const float tex_w = m_loaded_texture->width<float>();
                    const float tex_h = m_loaded_texture->height<float>();
                    const int margin_x = m_margins[0];
                    const int margin_y = m_margins[1];
                    const int region_w = m_region_size[0];
                    const int region_h = m_region_size[1];
                    const int sep_x = m_seperation[0];
                    const int sep_y = m_seperation[1];
                    const float x = static_cast<float>(f.x * (region_w + sep_x) + margin_x) / tex_w;
                    const float y = static_cast<float>(f.y * (region_h + sep_y) + margin_y) / tex_h;
                    const float w = static_cast<float>(f.w * region_w) / tex_w;
                    const float h = static_cast<float>(f.h * region_h) / tex_h;
                    ImVec2 uv0{ x, y };
                    ImVec2 uv1{ x + w, y + h };

                    // Preview size
                    const float scale = 4.0f;
                    ImVec2 preview_size{ region_w * scale, region_h * scale };
                    ImGui::Image(m_loaded_texture->id(), preview_size, uv0, uv1);
                } else {
                    // No frames to show
                    m_preview_index = 0;
                    m_preview_accum = 0.0f;
                    ImGui::Text("No frames to preview.");
                }

                ImGui::End();
            }
        }
    }

    texture_editor::TextureScaleResult texture_editor::computeDesiredSize(
        const ImVec2& avail, float tex_w, float tex_h, float display_scale) const
    {
        TextureScaleResult result;
        result.vertical_crop = false;
        result.desired_size = ImVec2{ tex_w * display_scale, tex_h * display_scale };
        result.full_zoom_height = result.desired_size.y;

        if(m_texture_scale > 1.0f) {
            // Always occupy full available width when zoom > 1.
            float width_scale = avail.x / (tex_w * display_scale);
            result.desired_size.x = avail.x;
            result.desired_size.y = result.full_zoom_height * width_scale;
            result.full_zoom_height = result.desired_size.y;
            if(result.desired_size.y > avail.y) {
                // Crop vertically (keep width, clamp height to avail.y)
                result.vertical_crop = true;
                result.desired_size.y = avail.y;
            }
        } else {
            // For initial fit/zoom <=1, clamp uniformly if exceeding available.
            if(result.desired_size.x > avail.x || result.desired_size.y > avail.y) {
                const float clamp_factor = std::min(avail.x / result.desired_size.x, avail.y / result.desired_size.y);
                result.desired_size.x *= clamp_factor;
                result.desired_size.y *= clamp_factor;
            }
        }
        return result;
    }

    texture_editor::UVWindow texture_editor::computeUVWindow(
        bool vertical_crop, float full_zoom_height, const ImVec2& desired_size) const
    {
        UVWindow window;
        float crop_scale = std::max(m_texture_scale, 1.0f);
        window.uv_width = 1.0f / crop_scale;
        window.uv_height = 1.0f / crop_scale;

        // If we cropped vertically, reduce the UV vertical span proportionally.
        if(vertical_crop) {
            float crop_fraction = desired_size.y / full_zoom_height;
            window.uv_height *= crop_fraction;
        }

        window.uv0 = ImVec2{
            (m_texture_scale <= 1.0f) ? 0.0f : m_dx,
            (m_texture_scale <= 1.0f) ? 0.0f : m_dy
        };
        window.uv1 = ImVec2{
            (m_texture_scale <= 1.0f) ? 1.0f : (m_dx + window.uv_width),
            (m_texture_scale <= 1.0f) ? 1.0f : (m_dy + window.uv_height)
        };
        return window;
    }

    void texture_editor::updatePanOffsets(float uv_width, float uv_height)
    {
        m_dx = std::clamp(m_dx, 0.0f, 1.0f - uv_width);
        m_dy = std::clamp(m_dy, 0.0f, 1.0f - uv_height);
    }

    bool texture_editor::onEvent(const core::event& evt, bool swallowed)
    {
        (void)evt;
        // Removed mouse wheel zoom handling, now handled in onRender

        return swallowed;
    }

    const std::string& texture_editor::getSelectedTexturePath()
    {
        return m_selected_file;
    }
}