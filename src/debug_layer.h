#pragma once 

#include <array>
#include <cstddef>
#include <vector>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/ringbuffer_sink.h>

#include <glm/glm.hpp>

#include "imgui.h"

#include "debug/texture_editor.h"
#include "debug/ps_editor.h"
#include "debug/planet_visualizer.h"
#include "debug/mapgen.h"
#include "layer.h"

#include "character.h"
#include "monster.h"

class image;

class tile_edit
{
public:
    tile_edit() = default;
    ~tile_edit() = default;
    void onRender();
private:
    void uploadImage(tr::texture_object_ptr& texture, const image& pixels);
    bool tileControls();
    bool characterControls();
    bool monsterControls();

    tr::texture_object_ptr m_tile_texture;
    tr::texture_object_ptr m_preview_texture;
    tr::texture_object_ptr m_character_texture;
    character_spec m_character{ character_spec::random(1) };
    tr::texture_object_ptr m_monster_texture;
    monster_spec m_monster{ monster_spec::random(2) };
    float m_thickness{ 2.5f };
    float m_amplitude{ 1.5f };
    float m_wobble_frequency{ 0.06f };
    float m_pressure{ 0.25f };
    int m_wall_variants{ 2 };
    int m_floor_variants{ 4 };
    int m_seed{ 1 };
    int m_tile_size{ 64 };
    glm::vec4 m_color{ 0.17f, 0.17f, 0.17f, 1.0f };   // ink
    glm::vec4 m_color_a{ 0.96f, 0.95f, 0.92f, 1.0f }; // floor paper
    glm::vec4 m_color_b{ 0.87f, 0.85f, 0.80f, 1.0f }; // wall paper
    std::array<int, 2> m_border{ 8, 8 };
};

class debug_layer final : public core::layer 
{
public:
    explicit debug_layer(std::string_view name, size_t max_messages = 1024, size_t max_messages_shown = 128);
    ~debug_layer();

    bool onEvent(const core::event& evt, bool swallowed) override;
    void onUpdate(double delta) override;
    void onRender() override;

    void setMaxShowMessages(size_t max_shown) noexcept { m_max_shown = max_shown; }
private:
    void tile_edit_window();

    bool m_show{ false };
    bool m_show_console{ true };
    size_t m_max_messages{ 1024 };
    size_t m_max_shown{ 128 };
    bool m_scroll_to_bottom{ true };
    std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> m_ringbuffer_sink;
    std::string m_debug_font_data;
    std::string m_console_font_data;
    ImFont* m_console_font{ nullptr };
    ImFont* m_debug_font{ nullptr };
    
    bool m_show_tile_edit_window{ false };
    tile_edit m_tile_editor;

    debug::texture_editor m_texture_editor;
    debug::particle_system_editor m_ps_editor;
    debug::planet_visualizer m_planet_editor;
    debug::mapgen m_map_generator;
};