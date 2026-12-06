#pragma once 

#include <deque>
#include <set>

#include <flecs.h>
#include <nlohmann/json.hpp>
#include "wren.hpp"

#include "signal_queue.h"

#include "file_notifier.h"
#include "layer.h"

#include "tr/tr_graphics_api.h"
#include "tr/tr_font.h"
#include "tr/tr_render.h"

#include <SDL3/SDL_mouse.h>

#include "animated_sprite_renderer.h"

#include "map_render.h"
#include "rl/actions.h"
#include "rl/items.h"

#include "components/combat_intent.h"
#include "components/harmable.h"

enum class entity_signal 
{
    // entity_damaged,
    // entity_healed,
    // entity_died,
    movement_ended,
};

class game_layer final : public core::layer 
{
public:
    explicit game_layer(std::string_view name, const nlohmann::json& game_data);
    ~game_layer() override;

    bool onEvent(const core::event& evt, bool swallowed) override;
    void onUpdate(double delta) override;
    void onRender() override;
    void onResize(int width, int height) override;

private:
    // void combatSystem(flecs::iter& it);
    // void movementSystem(flecs::iter& it);
    void loadComponents(const nlohmann::json& j);
    void updatePlayerVisibility();
    bool screenToMapCoords(float mouse_x, float mouse_y, rl::map_location& loc);
    glm::vec3 mapToScreenCoords(const rl::map_location& loc);
    glm::mat4 calcViewMatrix();
    void cancelTargeting();
    bool handleRangedTargeting(float mx, float my);
    /// Create the map contents, player, mobs and systems for one run.
    void startRun();
    /// Throw away the current run and start a new one.
    void restart();
    /// Start using an ability, entering targeting mode if it needs a target.
    void useAbility(const std::string& name);

    WrenVM* createWrenVM();
    static void wrenWriteFn(WrenVM* vm, const char* text);
    static void wrenErrorFn(WrenVM* vm, WrenErrorType errorType, const char* module, const int line, const char* msg);
    static WrenLoadModuleResult wrenLoadModuleFn(WrenVM* vm, const char* name);
    
    nlohmann::json m_game_data;
    flecs::world m_world;
    /// The player entity.
    flecs::entity m_player;
    /// Entities that live in the world. N.B. Player is always entity 0.
    std::vector<flecs::entity> m_entities;
    /// These are items that are present in the world (on the ground).
    std::vector<flecs::entity> m_world_items;

    /// Prefab entities for easy instantiation.
    std::map<std::string, flecs::entity> m_prefabs;

    std::unique_ptr<WrenVM, void(*)(WrenVM*)> m_vm;
    file_notifier m_file_notifier;

    std::shared_ptr<rl::dungeon_map> m_map1;

    // tr::shader_ptr m_sdf_shader;
    // std::unique_ptr<tr::sprite_batcher_2d> m_map_sb;
    // std::unique_ptr<tr::sprite_batcher_2d> m_sb_entities;
    // tr::font m_square_font;
    std::unique_ptr<map_render> m_mr;
    // std::any m_mr_model_id{ };
    // bool m_map_model_changed{ true };
    // glm::mat4 m_map_model{ 1.0f };

    // float m_font_pixel_size{ 0.45f };

    // tr::color_target_ptr m_no_alpha_blend_ct;

    // Rendering related state
    glm::ivec2 m_logical_map_size{ 0 };
    glm::ivec2 m_drawable_map_size{ 0 };
    glm::mat4 m_camera{ 1.0f };
    glm::mat4 m_view{ 1.0f };
    tr::shader_ptr m_shader;
    renderer::animated_sprites m_animated_sprite_renderer;
    // Animated targeting markers per highlighted tile
    std::map<rl::map_location, renderer::sprite_instance*> m_target_markers;
    /// @brief The offset of the map in the world. Used for converting between screen and map coordinates.
    glm::vec3 m_map_offset{ 0.0f };
    glm::vec3 m_last_camera_pos{ 0.0f };
    SDL_Cursor* m_crosshair_cursor{ nullptr };
    /// @brief Time accumulator for target flash effect
    float m_target_flash_time{ 0.0f };

    std::deque<rl::player_action> m_player_actions;
    size_t m_turn_count{ 0 };
    bool m_ui_update{ true };

    rl::abilities m_abilities;
    rl::items m_items;

    // Need to seperate out targeting state from spell state.
    bool m_need_mouse_target{ false };

    const rl::ability* m_selected_ability{ nullptr };

    // int m_spell_range{ 0 };
    // int m_spell_area{ 0 };
    // int m_spell_mana_cost{ 0 };
    std::set<rl::map_location> m_highlighted_tiles;

    // signals/slots for game events
    core::SignalQueue<entity_signal, flecs::entity&> m_signal_queue;
};
