#include <spdlog/spdlog.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "ImGuiFileDialog.h"
#include "CustomFont.cpp"

#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>

#include "tr/resource.h"
#include "tr/tr_framebuffer.h"
#include "tr/tr_viewport.h"
#include "core_util.h"

#include "application.h"
#include "debug/debug_icons.h"
#include "debug_layer.h"

#include "lines.h"


debug_layer::debug_layer(std::string_view name, size_t max_messages, size_t max_messages_shown)
    : core::layer(name)
    , m_max_messages(max_messages)
    , m_max_shown(max_messages_shown)
    , m_ringbuffer_sink(std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(m_max_messages))
{
    m_ringbuffer_sink->set_level(spdlog::level::info);

    // N.B. the call to sinks() is not thread safe, so adding a new sink should only be done during
    // initialisation when we can reason about threads accessing the logger.
    spdlog::get("console")->sinks().emplace_back(m_ringbuffer_sink);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;   // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;    // Enable Gamepad Controls
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;     // Multiple view ports
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;       // Allow docking of imgui windows
#ifdef __EMSCRIPTEN__
    // For an Emscripten build we are disabling file-system access, so let's not attempt to do a fopen() of the imgui.ini file.
    // You may manually call LoadIniSettingsFromMemory() to load settings from your own storage.
    io.IniFilename = nullptr;
#endif // __EMSCRIPTEN__
    
    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    // When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
    ImGuiStyle& style = ImGui::GetStyle();
    if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImFontConfig font_cfg = ImFontConfig();
    font_cfg.FontDataOwnedByAtlas = false;

    m_debug_font_data = tr::resource::load("fonts/roboto/Roboto-VariableFont_wdth,wght.ttf");
    m_debug_font = io.Fonts->AddFontFromMemoryTTF(m_debug_font_data.data(), static_cast<int>(m_debug_font_data.size()), 16.0f, &font_cfg);
    if (m_debug_font == nullptr)
        log_throw("Invalid ImGui font");

    m_console_font_data = tr::resource::load("fonts/0xProto/0xProtoNerdFont-Regular.ttf");
    m_console_font = io.Fonts->AddFontFromMemoryTTF(m_console_font_data.data(), static_cast<int>(m_console_font_data.size()), 12.0f, &font_cfg);
    if (m_console_font == nullptr)
        log_throw("Invalid ImGui font");

    // Setup Platform/Renderer backends
    //auto size = core::application::get().getFramebufferSize();
    auto& wnd = core::application::get().getWindow();
    ImGui_ImplSDL3_InitForOpenGL(wnd.getWindow(), wnd.getContext());
    ImGui_ImplOpenGL3_Init(wnd.glsl_version().c_str());

    // tr::color_target_description particle_blend_desc {
    //     .m_blend_enabled = true,
    //     .m_src_color_blend_factor = tr::blend_factor::src_alpha,
    //     .m_dst_color_blend_factor = tr::blend_factor::one,

    //     .m_src_alpha_blend_factor = tr::blend_factor::src_alpha,
    //     .m_dst_alpha_blend_factor = tr::blend_factor::one,

    //     .m_color_blend_op = tr::blend_op::add,
    //     .m_alpha_blend_op = tr::blend_op::add,
    // };
    // m_particle_blend_ct = gfx.createColorTarget(particle_blend_desc);

    // stuff that needs initialised after imgui is.
    m_texture_editor.init();
    m_ps_editor.init();
    m_planet_editor.init();
    m_map_generator.init();

    // Initialise various items for ImGuiFileDialog.
    const float vFontSize = 14;
    static const ImWchar icons_ranges_3[] = {ICON_MIN_IGFD, ICON_MAX_IGFD, 0};
    ImFontConfig icons_config_3;
    icons_config_3.MergeMode  = true;
    icons_config_3.PixelSnapH = true;
    auto glyphs = ImGui::GetIO().Fonts->AddFontFromMemoryCompressedBase85TTF(FONT_ICON_BUFFER_NAME_IGFD, vFontSize, &icons_config_3, icons_ranges_3);

    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByExtention, ".json", ImVec4(1.0f, 1.0f, 0.0f, 0.9f), ICON_IGFD_FILE_PIC, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByExtention, ".toml", ImVec4(0.0f, 0.0f, 1.0f, 0.9f), ICON_IGFD_FILE_PIC, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByExtention, ".tga", ImVec4(1.0f, 0.0f, 1.0f, 0.9f), ICON_IGFD_FILE_PIC, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByExtention, ".png", ImVec4(0.0f, 1.0f, 1.0f, 0.9f), ICON_IGFD_FILE_PIC, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByExtention, ".gif", ImVec4(0.0f, 1.0f, 0.5f, 0.9f), "[GIF]");
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByTypeDir, nullptr, ImVec4(0.5f, 1.0f, 0.9f, 0.9f), ICON_IGFD_FOLDER, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByTypeFile, nullptr, ImVec4(0.2f, 0.9f, 0.2f, 0.9f), ICON_IGFD_FILE, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByTypeDir | IGFD_FileStyleByTypeLink, nullptr, ImVec4(0.8f, 0.8f, 0.8f, 0.8f), ICON_IGFD_FOLDER, glyphs);
    ImGuiFileDialog::Instance()->SetFileStyle(IGFD_FileStyleByTypeFile | IGFD_FileStyleByTypeLink, nullptr, ImVec4(0.8f, 0.8f, 0.8f, 0.8f), ICON_IGFD_FILE, glyphs);

}

bool debug_layer::onEvent(const core::event& evt, bool swallowed)
{
    const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());

    if(e->type == SDL_EVENT_KEY_UP) {
        if(e->key.scancode == SDL_SCANCODE_GRAVE) {
            m_show = !m_show;
        } else if (e->key.scancode == SDL_SCANCODE_C) {
            static bool cull { false };
            cull = !cull;
            core::application::get().getGraphics().enableCulling(cull);
            spdlog::info("Culling was {}.", cull ? "enabled" : "disabled");
        }
    // } else if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_UP) {
    //     // If the animation debug window is shown and not paused, we want to capture mouse clicks for camera control.
    //     if(m_show_animation_debug_window) {
    //         swallowed = true;
    //         if(e->button.button == SDL_BUTTON_LEFT) {
    //             m_mouse_dragging = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? true : false;
    //         } else if(e->button.button == SDL_BUTTON_RIGHT) {
    //             // XXX Right mouse button down to drag camera around.
    //         }
    //     }
    // } else if(e->type == SDL_EVENT_MOUSE_MOTION) {
    //     if(m_show_animation_debug_window && m_mouse_dragging) {
    //         float dx = static_cast<float>(e->motion.xrel);
    //         float dy = static_cast<float>(e->motion.yrel);
    //         // Update the animation camera based on mouse movement.
    //         m_anim_camera.processMouseDrag(dx, dy);
    //         m_camera_dirty = true;
    //         swallowed = true;
    //     } else if(!m_show_animation_debug_window) {
    //         swallowed = true;
    //         m_mouse_dragging = false;
    //     }
    }

    if(m_show && m_ps_editor.shown()) {
        swallowed = m_ps_editor.onEvent(evt, swallowed);
    }
    
    if(m_show && m_texture_editor.shown()) {
        swallowed = m_texture_editor.onEvent(evt, swallowed);
    }

    if(!swallowed && m_show) {
        ImGui_ImplSDL3_ProcessEvent(e);

        auto& io = ImGui::GetIO();
        if(io.WantCaptureMouse || io.WantCaptureKeyboard) {
            return true;
        }
   }
    return swallowed;
}

void debug_layer::onUpdate(double delta)
{
    if(m_show && m_ps_editor.shown()) {
        m_ps_editor.onUpdate(static_cast<float>(delta));
    }

    if(m_show && m_planet_editor.shown()) {
        m_planet_editor.onUpdate(static_cast<float>(delta));
    }

    if(m_show && m_map_generator.shown()) {
        m_map_generator.onUpdate(static_cast<float>(delta));
    }
}

void debug_layer::onRender()
{
    if(m_show) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Debug Settings", &m_show);
        ImGuiIO& io = ImGui::GetIO();
        // Render the FBO texture to an imgui window.
        //ImGui::Image(fbo.texture_id(), ImVec2(fbo.widthf(), fbo.heightf()), ImVec2(0.f, 1.f), ImVec2(1.f, 0.f));
        ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);
        ImGui::Checkbox("Show Console", &m_show_console);
        bool show_particle_editor = m_ps_editor.shown();
        ImGui::Checkbox("Show Particle System Editor Window", &show_particle_editor);
        m_ps_editor.setShown(show_particle_editor);
        ImGui::Checkbox("Show Tile Edit Window", &m_show_tile_edit_window);
        bool show_texture_editor = m_texture_editor.shown();
        ImGui::Checkbox("Show Texture Editor Window", &show_texture_editor);
        m_texture_editor.setShown(show_texture_editor);
        bool show_planet_editor = m_planet_editor.shown();
        ImGui::Checkbox("Show Planet Window", &show_planet_editor);
        m_planet_editor.setShown(show_planet_editor);
        bool show_mapgen = m_map_generator.shown();
        ImGui::Checkbox("Show Map Generator", &show_mapgen);
        m_map_generator.setShown(show_mapgen);
        ImGui::End();

        if(m_show_console) {
            ImGui::Begin("Console");
            // XXX max messages to show etc. filter pattern?
            const char* const log_filters[] = { "Trace", "Debug", "Info", "Warn", "Error", "Critical", "Off" };
            const int level = m_ringbuffer_sink->level();
            static_assert(IM_ARRAYSIZE(log_filters) == spdlog::level::level_enum::n_levels);

            if(ImGui::BeginCombo("##LogLevel", log_filters[level], ImGuiComboFlags_None)) {
                for(int n = 0; n < IM_ARRAYSIZE(log_filters); n++)
                {
                    bool is_selected = (level == n); 
                    if(ImGui::Selectable(log_filters[n], is_selected)) {
                        m_ringbuffer_sink->set_level(spdlog::level::level_enum(n));
                    }
                    if(is_selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::BeginChild("Log");
            ImGui::PushFont(m_console_font);
            std::vector<std::string> log_messages = m_ringbuffer_sink->last_formatted(m_max_shown);
            for(const auto& msg : log_messages) {
                ImGui::Text("%s", msg.c_str());
            }
            // Magic to scroll to the bottom of the list, unless you have manually scrolled it to another position.
            if(m_scroll_to_bottom && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::PopFont();
            ImGui::EndChild();
            ImGui::End();
        }

        if(m_show_tile_edit_window) {
            m_tile_editor.onRender();
        }
        
        if(m_ps_editor.shown()) {
            m_ps_editor.onRender();
        }

        if(m_texture_editor.shown()) {
            m_texture_editor.onRender();
        }

        if(m_planet_editor.shown()) {
            m_planet_editor.onRender();
        }

        if(m_map_generator.shown()) {
            m_map_generator.onRender();
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Update and Render additional Platform Windows
        if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            auto& wnd = core::application::get().getWindow();
            SDL_Window* backup_current_window = wnd.getWindow();
            SDL_GLContext backup_current_context = wnd.getContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            // XXX replace with wnd.makeCurrent();
            SDL_GL_MakeCurrent(backup_current_window, backup_current_context);
        }
    }
}

debug_layer::~debug_layer()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    debug::ResetDebugIconTextureAtlas();
}

void tile_edit::uploadImage(tr::texture_object_ptr& texture, const image& pixels)
{
    // Recreate the texture when the size changes (variant counts change the sheet height).
    if (texture && texture->width<int>() == pixels.getWidth() && texture->height<int>() == pixels.getHeight()) {
        texture->update(0, 0, pixels.getWidth(), pixels.getHeight(), pixels.getData());
        return;
    }
    texture = core::application::get().getGraphics().createTextureFromMemory(
        pixels.getData(), pixels.getWidth(), pixels.getHeight(), 4, tr::data_format::UINT8);
}

bool tile_edit::tileControls()
{
    bool changed { false };
    changed |= ImGui::SliderFloat("Thickness", &m_thickness, 0.5f, 8.0f);
    changed |= ImGui::SliderFloat("Wobble", &m_amplitude, 0.0f, 6.0f);
    changed |= ImGui::SliderFloat("Wobble frequency", &m_wobble_frequency, 0.01f, 0.3f);
    changed |= ImGui::SliderFloat("Pen pressure", &m_pressure, 0.0f, 0.6f);
    changed |= ImGui::SliderInt2("Border", m_border.data(), 0, m_tile_size / 2);
    changed |= ImGui::SliderInt("Wall variants", &m_wall_variants, 1, 4);
    changed |= ImGui::SliderInt("Floor variants", &m_floor_variants, 1, 4);
    changed |= ImGui::InputInt("Seed", &m_seed);
    changed |= ImGui::ColorEdit4("Ink", glm::value_ptr(m_color));
    changed |= ImGui::ColorEdit4("Floor", glm::value_ptr(m_color_a));
    changed |= ImGui::ColorEdit4("Wall", glm::value_ptr(m_color_b));
    return changed;
}

bool tile_edit::characterControls()
{
    bool changed { false };
    if (ImGui::Button("Randomise")) {
        m_character = character_spec::random(m_character.seed + 1);
        changed = true;
    }
    ImGui::SameLine();
    int seed = static_cast<int>(m_character.seed);
    if (ImGui::InputInt("Wobble seed", &seed)) {
        m_character.seed = static_cast<uint32_t>(seed);
        changed = true;
    }
    for (size_t part = 0; part < feature_count; ++part) {
        const auto which = static_cast<feature>(part);
        if (which == feature::species)
            continue; // characters are human; species live in the Monster tab
        const auto options = featureOptions(which);
        int choice = m_character[which];
        if (ImGui::Combo(featureName(which), &choice, options.data(), static_cast<int>(options.size()))) {
            m_character.set(which, choice);
            changed = true;
        }
    }
    return changed;
}

bool tile_edit::monsterControls()
{
    bool changed { false };
    if (ImGui::Button("Randomise")) {
        const uint32_t seed = (m_monster.humanoid ? m_monster.body.seed : m_monster.beast.seed) + 1;
        m_monster = monster_spec::random(seed);
        changed = true;
    }

    // One list of kinds: the humanoid species (every species but human), then the creatures.
    const int species_count = static_cast<int>(featureOptions(feature::species).size()) - 1;
    std::vector<const char*> kinds;
    for (int species = 1; species <= species_count; ++species)
        kinds.push_back(featureOptions(feature::species)[static_cast<size_t>(species)]);
    for (size_t kind = 0; kind < creature_count; ++kind)
        kinds.push_back(creatureName(static_cast<creature>(kind)));
    int kind = m_monster.humanoid ? m_monster.body[feature::species] - 1 : species_count + static_cast<int>(m_monster.beast.kind);
    if (ImGui::Combo("Kind", &kind, kinds.data(), static_cast<int>(kinds.size()))) {
        m_monster.humanoid = kind < species_count;
        if (m_monster.humanoid)
            m_monster.body.set(feature::species, kind + 1).suitSpecies();
        else
            m_monster.beast.kind = static_cast<creature>(kind - species_count);
        changed = true;
    }

    const auto combo = [&](const char* name, std::span<const char* const> options, int current, auto apply) {
        if (ImGui::Combo(name, &current, options.data(), static_cast<int>(options.size()))) {
            apply(current);
            changed = true;
        }
    };
    if (m_monster.humanoid) {
        int seed = static_cast<int>(m_monster.body.seed);
        if (ImGui::InputInt("Wobble seed", &seed)) {
            m_monster.body.seed = static_cast<uint32_t>(seed);
            changed = true;
        }
        for (size_t part = 0; part < feature_count; ++part) {
            const auto which = static_cast<feature>(part);
            if (which != feature::species)
                combo(featureName(which), featureOptions(which), m_monster.body[which], [&](int option) { m_monster.body.set(which, option); });
        }
    } else {
        int seed = static_cast<int>(m_monster.beast.seed);
        if (ImGui::InputInt("Wobble seed", &seed)) {
            m_monster.beast.seed = static_cast<uint32_t>(seed);
            changed = true;
        }
        for (size_t part = 0; part < trait_count; ++part) {
            const auto which = static_cast<trait>(part);
            if (creatureUses(m_monster.beast.kind, which))
                combo(traitName(which), traitOptions(which), m_monster.beast[which], [&](int option) { m_monster.beast.set(which, option); });
        }
    }
    return changed;
}

void tile_edit::onRender()
{
    bool redraw_tile{ false };
    bool redraw_character{ false };
    bool redraw_monster{ false };

    // Controls for the tiles and the characters share the Tile Editor window, as tabs.
    ImGui::Begin("Tile Editor");
    if (ImGui::BeginTabBar("TileEditorTabs")) {
        if (ImGui::BeginTabItem("Tiles")) {
            redraw_tile = tileControls();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Character")) {
            redraw_character = characterControls();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Monster")) {
            redraw_monster = monsterControls();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();

    if (redraw_character || !m_character_texture)
        uploadImage(m_character_texture, drawCharacter(m_character, 128));
    if (redraw_monster || !m_monster_texture)
        uploadImage(m_monster_texture, drawMonster(m_monster, 128));

    if (redraw_tile || !m_tile_texture || !m_preview_texture) {
        lines line;
        line.setThickness(m_thickness)
            .setAmplitude(m_amplitude)
            .setWobbleFrequency(m_wobble_frequency)
            .setPressure(m_pressure)
            .setSeed(static_cast<uint32_t>(m_seed))
            .setBorder(m_border[0], m_border[1])
            .setWallVariants(m_wall_variants)
            .setFloorVariants(m_floor_variants)
            .setColor(m_color)
            .setColorA(m_color_a)
            .setColorB(m_color_b);
        image sheet;
        line.genTiles(sheet, m_tile_size, m_tile_size);
        uploadImage(m_tile_texture, sheet);

        // A small dungeon built from the sheet, so the tiles can be judged in use.
        uploadImage(m_preview_texture, line.assembleMap(sheet, m_tile_size, m_tile_size, lines::previewLayout()));
    }

    // The preview lives in the existing Tile View window, as its first tab, so it shows up wherever
    // that window is docked rather than as a new window that might open somewhere out of sight.
    ImGui::Begin("Tile View", nullptr, ImGuiWindowFlags_HorizontalScrollbar);
    if (ImGui::BeginTabBar("TileViewTabs")) {
        const auto show = [](const tr::texture_object_ptr& texture) {
            ImGui::Image((ImTextureID)(uintptr_t)texture->id(),
                ImVec2(texture->width<float>(), texture->height<float>()), ImVec2(0, 0), ImVec2(1, 1));
        };
        if (ImGui::BeginTabItem("Preview")) {
            show(m_preview_texture);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Sheet")) {
            show(m_tile_texture);
            ImGui::EndTabItem();
        }
        // Characters and monsters have transparent backgrounds; show them on paper at 3x.
        const auto showOnPaper = [](const tr::texture_object_ptr& texture) {
            const ImVec2 corner = ImGui::GetCursorScreenPos();
            const ImVec2 size { texture->width<float>() * 3.0f, texture->height<float>() * 3.0f };
            ImGui::GetWindowDrawList()->AddRectFilled(corner, ImVec2(corner.x + size.x, corner.y + size.y), IM_COL32(245, 242, 235, 255));
            ImGui::Image((ImTextureID)(uintptr_t)texture->id(), size, ImVec2(0, 0), ImVec2(1, 1));
        };
        if (ImGui::BeginTabItem("Character")) {
            showOnPaper(m_character_texture);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Monster")) {
            showOnPaper(m_monster_texture);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}
