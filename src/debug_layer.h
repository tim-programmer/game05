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

class tile_edit
{
public:
    tile_edit() = default;
    ~tile_edit() = default;
    void onRender();
private:
    tr::texture_object_ptr m_tile_texture;
    int m_thickness{ 1 };
    float m_perturbation_chance{ 0.2f };
    int m_amplitude{ 2 };
    glm::vec4 m_color{ 0, 0, 0, 255 };
    glm::vec4 m_color_a{ 0x47 / 255.0f, 0x44 / 255.0f, 0x41 / 255.0f, 0xff / 255.0f };  // #474441ff
    glm::vec4 m_color_b{ 0x49 / 255.0f, 0x30 / 255.0f, 0x01 / 255.0f, 0xff / 255.0f };  // #493001ff
    std::array<int, 2> m_border{ 3, 3 };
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