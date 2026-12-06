#pragma once 

#include <deque>
#include <set>

#include <flecs.h>
#include <nlohmann/json.hpp>
#include "wren.hpp"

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

    /// Prefab entities for easy instantiation.
    std::map<std::string, flecs::entity> m_prefabs;

    std::unique_ptr<WrenVM, void(*)(WrenVM*)> m_vm;

    std::shared_ptr<rl::dungeon_map> m_map1;

    std::unique_ptr<map_render> m_mr;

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

    std::set<rl::map_location> m_highlighted_tiles;
};
