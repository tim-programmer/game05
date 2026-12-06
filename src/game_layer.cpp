#include <SDL3/SDL_events.h>
#include <spdlog/spdlog.h>

#include <glm/gtc/type_ptr.hpp>

#include <core_util.h>
#include <tr/resource.h>

#include "rl/prefabs.h"
#include "rl/rl_map.h"
#include "rl/turn_systems.h"

#include "application.h"
#include "tr/tr_camera.h"
#include "game_layer.h"
#include "hud_snapshot.h"
#include "messages.h"
#include "wren_prefabs.h"
#include "viewport_layout.h"
#include "rng.h"
#include "dice.h"

#include "components/actor.h"
#include "components/harmable.h"
#include "components/inventory.h"
#include "components/mana.h"
#include "components/stamina.h"
#include "components/stats.h"

using rl::location;

struct collectible
{
    rl::item item;
    rl::map_location loc;
};

struct drawable
{
    // codepoint for the glyph to draw.
    uint32_t glyph;
    glm::u8vec4 color;
};

struct regeneration
{
    int health_amount;
    int mana_amount;
    int stamina_amount;
};

struct renderable
{
    //renderer::sprite_instance* sprite{ nullptr };
    renderer::sprite_instance* sprite;
};

struct hurt_animation
{
    float timer{ 0.0f };
    float duration{ 0.3f };  // Duration of hurt flash in seconds
};

struct movement_animation {
    glm::vec3 position;
    rl::map_location origin;
    float progress{ 0.0f };
    bool moving{ false };
};

/// Check if a location is within a certain range of a point.
/// Uses squared distance to avoid a sqrt call.
/// @param e_loc The entity location.
/// @param map_x The x coordinate of the point.
/// @param map_y The y coordinate of the point.
/// @param spell_range The range to check.
/// @return True if the location is within range, false otherwise.
bool within_range(const rl::map_location& e_loc, int map_x, int map_y, int spell_range)
{
    // N.B. this is very simple, does not account for walls or other obstacles.
    const int dx = e_loc.x - map_x;
    const int dy = e_loc.y - map_y;
    return (dx * dx + dy * dy) <= (spell_range * spell_range);
}

bool game_layer::screenToMapCoords(float mouse_x, float mouse_y, rl::map_location& loc)
{
    if (mouse_x < 0 || mouse_x >= m_logical_map_size.x
        || mouse_y < 0 || mouse_y >= m_logical_map_size.y)
        return false;

    loc.x = static_cast<rl::location_t>(std::floor((mouse_x + m_map_offset.x) / m_mr->getTileWidth()));
    loc.y = static_cast<rl::location_t>(std::floor((mouse_y + m_map_offset.y) / m_mr->getTileHeight()));
    return m_map1->isValid(loc);
}

glm::vec3 game_layer::mapToScreenCoords(const rl::map_location& loc)
{
    glm::vec3 screen_pos;

    // Need to know how big each map tile is in screen space.
    const float tile_width = m_mr->getTileWidth();
    const float tile_height = m_mr->getTileHeight();

    // Return the center of the tile by default
    // Sprites will be centered on this position, with origin as offset from tile top-left
    screen_pos.x = (loc.x + 0.5f) * tile_width;
    screen_pos.y = (loc.y + 0.5f) * tile_height;
    screen_pos.z = 0.f;

    return screen_pos;
}

void game_layer::updatePlayerVisibility()
{
    rl::updateVisibility(*m_map1, m_player);
    if (m_mr)
        m_mr->markDirty();
}

// void game_layer::movementSystem(flecs::iter& it)
// {
//     while(it.next()) {
//         auto locs = it.field<location>(0);

//         for(auto i : it) {
//             auto& loc = locs[i];

//             if(!loc.move_queue.empty() && !loc.is_moving) {
//                 // Start moving to the next location in the queue.
//                 loc.is_moving = true;
//                 loc.progress = 0.0f;
//                 spdlog::debug("Entity starting move from ({}, {}) to ({}, {})",
//                     loc.cur_loc.x, loc.cur_loc.y,
//                     loc.move_queue.front().x, loc.move_queue.front().y
//                 );
//             }

//             if(loc.is_moving) {
//                 // Move towards the next location in the queue.
//                 loc.progress += loc.movement_speed * static_cast<float>(it.delta_time());
//                 if(loc.progress >= 1.0f) {
//                     // Reached the target location.
//                     loc.position = mapToScreenCoords(loc.cur_loc);
//                     loc.move_queue.pop_front();
//                     loc.is_moving = false;
//                     loc.progress = 0.0f;
//                     loc.pre_loc = loc.cur_loc;
//                     spdlog::debug("Entity reached location ({}, {}) -- removed from queue",loc.cur_loc.x, loc.cur_loc.y);
//                 } else {
//                     const rl::map_location& target_loc = loc.move_queue.front();

//                     // Interpolate position.
//                     glm::vec3 new_pos{ 0.0f };
//                     new_pos = mapToScreenCoords(loc.pre_loc);
//                     loc.position = mapToScreenCoords(target_loc);
//                     loc.position = glm::mix(new_pos, loc.position, loc.progress);
//                 }
//             }
//         }
//     }
// }

void game_layer::wrenWriteFn(WrenVM*, const char* text)
{
    spdlog::info("{}", text);
}

void game_layer::wrenErrorFn(WrenVM*, WrenErrorType errorType, const char* module, const int line, const char* msg)
{
    switch (errorType) {
        case WREN_ERROR_COMPILE: {
            spdlog::error("[{} line {}] [Compile Error] {}", module, line, msg);
            break;
        } 
        case WREN_ERROR_STACK_TRACE: {
            spdlog::critical("[{} line {}] in {}", module, line, msg);
            break;
        } 
        case WREN_ERROR_RUNTIME: {
            spdlog::error("[Runtime Error] {}", msg);
            break;
        } 
    }
}

WrenLoadModuleResult game_layer::wrenLoadModuleFn(WrenVM* vm, const char* name)
{
    (void)vm;
    try {
        auto* script = new std::string(tr::resource::load(std::string(name) + ".wren"));
        return { script->c_str(), [](WrenVM*, const char*, WrenLoadModuleResult result) {
            delete static_cast<std::string*>(result.userData);
        }, script };
    } catch (const std::exception&) {
        return {};
    }
}

WrenVM* game_layer::createWrenVM()
{
    WrenConfiguration config;
    wrenInitConfiguration(&config);
    config.writeFn = &game_layer::wrenWriteFn;
    config.errorFn = &game_layer::wrenErrorFn;
    config.bindForeignMethodFn = bindWrenPrefabMethod;
    config.loadModuleFn = &game_layer::wrenLoadModuleFn;
    return wrenNewVM(&config);
}

/// Calculate a view matrix for the map, centered on the player.
/// scaling is the size of a single map square in world units.
/// The map is drawn in the XY plane, with Z pointing out of the screen.
/// @param player The player entity, which must have a rl::map_location component.
/// @param scaling The size of a single map square in world units.
/// @return A view matrix for rendering the map.
// glm::mat4 CalcMapViewMatrix(const flecs::entity& player, float cx, float cy, float scaling)
// {
//     // XXX bug The player is centered in the window not in the viewport defined by m_content_rect.
//     glm::vec3 pos{ 
//         player.get<rl::map_location>().x * scaling - cx,
//         player.get<rl::map_location>().y * scaling - cy,
//         2.f 
//     };
//     return glm::lookAt(pos, pos + glm::vec3(0, 0, -10.f), glm::vec3(0, 1.f, 0));
// }
glm::mat4 game_layer::calcViewMatrix()
{
    if (m_player.is_alive())
        m_last_camera_pos = m_player.get<movement_animation>().position;
    glm::vec3 screen_pos = m_last_camera_pos;

    const float map_width_px = m_map1->getWidth() * m_mr->getTileWidth();
    const float map_height_px = m_map1->getHeight() * m_mr->getTileHeight();
    const float content_width = m_logical_map_size.x;
    const float content_height = m_logical_map_size.y;

    if(map_width_px < content_width) {
        // Map is smaller than content rect width, center it.
        screen_pos.x = (map_width_px - content_width) / 2.0f;
    } else {
        const float map_w = map_width_px - content_width;
        screen_pos.x = glm::clamp(screen_pos.x - content_width / 2.0f, 0.0f, map_w);
    }
    if(map_height_px < content_height) {
        // Map is smaller than content rect height, center it.
        screen_pos.y = (map_height_px - content_height) / 2.0f;
    } else {
        const float map_h = map_height_px - content_height;
        screen_pos.y = glm::clamp(screen_pos.y - content_height / 2.0f, 0.0f, map_h);
    }
    // spdlog::debug("View matrix screen pos: {}, {}", screen_pos.x, screen_pos.y);
    m_map_offset = screen_pos;
    return glm::translate(glm::mat4(1.0f), -screen_pos);
}

void game_layer::loadComponents(const nlohmann::json& j)
{
    for(const auto& [name, data] : j.items()) {
        spdlog::info("Loading component: {}", name);
        ecs_size_t size = 0;
        for(const auto& [field_name, field_type] : data.items()) {
            const auto field_str = field_type.get<std::string>();
            spdlog::info("  Field: {} Type: {}", field_name, field_str);
            if(field_str == "int32" || field_str == "uint32") {
                size += sizeof(int32_t);
            } else if(field_str == "int16"|| field_str == "uint16") {
                size += sizeof(int16_t);
            } else if(field_str == "int64"|| field_str == "uint64") {
                size += sizeof(int64_t);
            } else if(field_str == "float32") {
                size += sizeof(float);
            } else if(field_str == "float64") {
                size += sizeof(double);
            } else if(field_str == "string") {
                size += sizeof(std::string);
            } else {
                log_throw("Unknown field type: {}", field_str);
            }   
        }

        ecs_component_desc_t desc{};
        desc.type.size = size;
        desc.type.alignment = alignof(std::max_align_t);
        desc.type.name = name.c_str();

        ecs_component_init(m_world, &desc);
        spdlog::info("Registered component: {} (size: {}, alignment: {})", 
            name, 
            desc.type.size,
            desc.type.alignment
        );
    }
}

game_layer::game_layer(std::string_view name, const nlohmann::json& game_data)
    : core::layer(name)
    , m_game_data(game_data)
    , m_vm(createWrenVM(), wrenFreeVM)
{
    m_file_notifier.watch(tr::resource::get_resource_path());

    m_animated_sprite_renderer.createSprite("player", game_data["player"]["render"]);

    if(!game_data.contains("script")) {
        log_throw("Game data missing 'script' entry!");
    }
    const auto scriptName = game_data["script"].get<std::string>();
    const auto source = tr::resource::load(scriptName);
    if (loadWrenPrefabs(m_vm.get(), tr::resource::get_stem(scriptName), source, m_game_data) != WREN_RESULT_SUCCESS)
        log_throw("Failed to initialize Wren prefab definitions from {}.", scriptName);

    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////
    // RL TESTING
    
    nlohmann::json map_control = tr::resource::load_json("map.json");
    m_map1 = std::make_shared<rl::dungeon_map>();
    // m_map1->generate(map_control);
    // m_map1->generateArena(map_control.value("width", 128), map_control.value("height", 128));
    // m_map1->generateArena(10, 10);
    m_map1->generateArena(50, 50);
    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////

    auto& app = core::application::get();
    const ViewportLayout layout(app.getWindowSize(), app.getFramebufferSize());
    m_drawable_map_size = layout.drawableMapSize();
    m_mr = std::make_unique<map_render>(m_map1, game_data["map"]["render"],
        m_drawable_map_size.x, m_drawable_map_size.y);
    m_logical_map_size = layout.logicalMapSize();

    // Optional: load targeting marker sprite if provided
    if(m_game_data.contains("targeting") && m_game_data["targeting"].contains("render")) {
        m_animated_sprite_renderer.createSprite("target_marker", m_game_data["targeting"]["render"]);
    }

    // Load abilities.
    m_abilities.load(m_game_data);
    // Load items
    m_items.load(m_game_data);

    if(!m_game_data.contains("mobs")) {
        log_throw("No mobs defined in game data!");
    }
    for (const auto& [name, data] : m_game_data["mobs"].items()) {
        if (!data.contains("render"))
            log_throw("Mob {} has no render data!", name);
        m_animated_sprite_renderer.createSprite(name, data["render"]);
    }

    startRun();

    const auto window = app.getWindowSize();
    onResize(window.x, window.y);
}

void game_layer::startRun()
{
    auto* player_sprite_instance = m_animated_sprite_renderer.createSpriteInstance("player");
    player_sprite_instance->setAnimation("idle-east");
    
    // Connect animation finished signal to switch back to idle
    player_sprite_instance->onAnimationFinished.connect([player_sprite_instance](const std::string&) {
        player_sprite_instance->setAnimation("idle-east");
    });

    // XXX The name should come from a character creation screen.
    std::string player_name { "Nameless Hero" };
    if (const auto names = m_game_data.value(nlohmann::json::json_pointer("/names/male/fixed"), nlohmann::json::array()); names.is_array() && !names.empty())
        player_name = names[static_cast<size_t>(rng::randomize(0, static_cast<int64_t>(names.size() - 1)))].get<std::string>();

    const auto player_spawn = m_map1->getSpawnPoints().front();
    const auto player_spawn_screen = mapToScreenCoords(player_spawn);
    m_player = m_world.entity("Player")
        .set<location>({ player_spawn, {} })
        .set<movement_animation>({ player_spawn_screen, player_spawn })
        .add<player_controlled>()
        .set<renderable>({ player_sprite_instance });
    rl::applyActorTags(m_player, player_name, m_game_data["player"].value("tags", nlohmann::json::object()), m_items);
    m_entities.push_back(m_player);
    spdlog::debug("Spawning player at tile position {}x{}, screen space: ({}, {}, {})", player_spawn.x, player_spawn.y, player_spawn_screen.x, player_spawn_screen.y, player_spawn_screen.z);

    updatePlayerVisibility();

    m_prefabs = rl::loadMobPrefabs(m_world, m_game_data["mobs"], m_items);

    // Each spawn entry places `count` mobs of one prefab on free floor tiles, naming them in order.
    for (const auto& spawn : m_game_data.value("spawns", nlohmann::json::array())) {
        const auto mob = spawn.at("mob").get<std::string>();
        const auto names = spawn.value("names", std::vector<std::string> {});
        const int count = spawn.value("count", 1);
        for (int n = 0; n < count; ++n) {
            const auto at = rl::findFreeSpawn(*m_map1, m_entities);
            if (!at) {
                spdlog::warn("Stopped spawning {} after {}: no unoccupied floor tile found.", mob, n);
                break;
            }
            auto* sprite = m_animated_sprite_renderer.createSpriteInstance(mob);
            sprite->setAnimation("idle-east");
            auto entity = rl::spawnFromPrefab(m_world, m_prefabs, mob)
                .set<location>({ *at, {} })
                .set<movement_animation>({ mapToScreenCoords(*at), *at })
                .set<renderable>({ sprite });
            if (static_cast<size_t>(n) < names.size())
                entity.get_mut<stats>().name = names[static_cast<size_t>(n)];
            m_entities.push_back(entity);
            spdlog::info("{} at {}, {}", mob, at->x, at->y);
        }
    }

    // Gameplay reports to the HUD and sprites through these hooks.
    rl::turn_hooks hooks;
    hooks.log = [this](const std::string& message) {
        core::application::get().postMessage({ "ui_layer", message });
        m_ui_update = true;
    };
    hooks.hurt = [](flecs::entity entity) {
        if (entity.has<hurt_animation>()) {
            entity.get_mut<hurt_animation>().timer = 0.0f;
            return;
        }
        entity.add<hurt_animation>();
        if (auto* rend = entity.try_get_mut<renderable>(); rend && rend->sprite)
            rend->sprite->setAnimation("hurt");
    };
    hooks.died = [this](flecs::entity entity) {
        if (auto* rend = entity.try_get_mut<renderable>(); rend && rend->sprite) {
            m_animated_sprite_renderer.destroyInstance(rend->sprite);
            rend->sprite = nullptr;
        }
        if (entity != m_player)
            return;
        const auto* wallet = entity.try_get<purse>();
        core::application::get().postMessage({ "ui_layer", GameOver {
            .turns = m_turn_count,
            .experience = entity.get<stats>().experience,
            .copper = wallet ? wallet->copper : 0 } });
    };
    hooks.playerActed = [this] {
        m_mr->markDirty();
        m_ui_update = true;
    };

    for (auto entity : m_entities)
        rl::applyStartingEquipment(entity, hooks);

    rl::registerTurnSystems(m_world, *m_map1, m_player, *m_abilities.getAbility("Attack"), m_entities, hooks);

    // System to update hurt animation timers
    m_world.system<hurt_animation>("HurtAnimationSystem").kind(flecs::OnUpdate).each([this](flecs::entity e, hurt_animation& hurt) {
        hurt.timer += this->m_world.delta_time();
        if (hurt.timer >= hurt.duration) {
            e.remove<hurt_animation>();
            if (auto* rend = e.try_get_mut<renderable>(); rend && rend->sprite)
                rend->sprite->setAnimation("idle-east");
        }
    });
    
    m_world.system<location, movement_animation, renderable>("RenderPositionUpdateSystem").kind(flecs::OnUpdate).each([this](flecs::entity e, location& loc, movement_animation& animation, renderable& rend) {
        // Handle movement interpolation
        if(animation.moving) {
            // Accumulate movement progress based on movement speed and delta time
            animation.progress += 5.0f * this->m_world.delta_time();
            
            if(animation.progress >= 1.0f) {
                // Reached destination
                loc.cur_loc = loc.move_queue.front();
                animation.position = mapToScreenCoords(loc.cur_loc);
                loc.move_queue.pop_front();
                animation.moving = false;
                animation.progress = 0.0f;
                
                // If player and no more moves queued, switch to idle
                if(e.has<player_controlled>() && loc.move_queue.empty() && rend.sprite) {
                    rend.sprite->setAnimation("idle-east");
                }

                if (e == m_player)
                    updatePlayerVisibility();

            } else {
                // Interpolate between start (pre_loc) and end (move_queue.front())
                const auto& target = loc.move_queue.front();
                const glm::vec3 start_pos = mapToScreenCoords(animation.origin);
                const glm::vec3 end_pos = mapToScreenCoords(target);
                const float t = glm::clamp(animation.progress, 0.0f, 1.0f);
                animation.position = glm::mix(start_pos, end_pos, t);
            }
        }

        // Start a new move if queue has entries and not currently moving
        if(!loc.move_queue.empty() && !animation.moving) {
            animation.origin = loc.cur_loc;
            animation.moving = true;
            animation.progress = 0.0f;
            
            // If player entity, switch to walk animation
            if(e.has<player_controlled>() && rend.sprite) {
                rend.sprite->setAnimation("walk-east");
            }
        }
    });
    // Update the UI.
    m_world.system("UpdateUI").kind(flecs::PostUpdate).run([this](flecs::iter&) {
        if(this->m_ui_update && this->m_player.is_alive()) {
            const auto* wallet = m_player.try_get<purse>();
            core::application::get().postMessage({ "ui_layer", HudSnapshot {
                m_player.get<stats>(), m_player.get<harmable>(), m_player.get<mana>(), m_player.get<stamina>(),
                wallet ? wallet->copper : 0 } });
        }
        this->m_ui_update = false;
    });
}

void game_layer::restart()
{
    cancelTargeting();
    for (auto entity : m_entities) {
        if (!entity.is_alive())
            continue;
        if (auto* rend = entity.try_get_mut<renderable>(); rend && rend->sprite)
            m_animated_sprite_renderer.destroyInstance(rend->sprite);
    }
    m_entities.clear();
    m_prefabs.clear();
    m_player_actions.clear();
    m_turn_count = 0;

    m_world.reset();
    m_map1->generateArena(50, 50);
    startRun();
    m_ui_update = true;
    core::application::get().postMessage({ "ui_layer", std::string("A new run begins.") });
}

game_layer::~game_layer()
{
    if (m_crosshair_cursor) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(m_crosshair_cursor);
        m_crosshair_cursor = nullptr;
    }
}

void game_layer::onResize(int width, int height)
{
    const ViewportLayout layout({ width, height }, core::application::get().getFramebufferSize());
    m_logical_map_size = layout.logicalMapSize();
    const auto drawableSize = layout.drawableMapSize();
    if (drawableSize != m_drawable_map_size) {
        m_drawable_map_size = drawableSize;
        m_mr->onResize(drawableSize.x, drawableSize.y);
    }

    m_camera = tr::CameraCreateOrtho(0, 0, m_logical_map_size.x, m_logical_map_size.y, -1.0f, 1.0f);
    m_view = calcViewMatrix();

    m_mr->setProjection(m_camera);
}

void game_layer::cancelTargeting()
{
    m_need_mouse_target = false;
    m_selected_ability = nullptr;
    SDL_SetCursor(SDL_GetDefaultCursor());
    m_target_flash_time = 0.0f;

    // Clear the color information. 
    m_highlighted_tiles.clear();

    // Destroy all targeting marker instances
    for(auto& kv : m_target_markers) {
        if(kv.second) {
            m_animated_sprite_renderer.destroyInstance(kv.second);
        }
    }
    m_target_markers.clear();
}

bool game_layer::handleRangedTargeting(float mx, float my)
{
    std::set<rl::map_location> previouslyHighlighted;
    previouslyHighlighted.swap(m_highlighted_tiles);

    rl::map_location target;
    if (screenToMapCoords(mx, my, target)
        && canTarget(*m_map1, m_player.get<location>().cur_loc, target, m_selected_ability->range)) {
        const int radius = m_selected_ability->area_of_effect;
        for (int y = -radius; y <= radius; ++y) {
            for (int x = -radius; x <= radius; ++x) {
                const rl::map_location tile{ target.x + x, target.y + y };
                if (!affectsTile(*m_map1, target, tile, radius))
                    continue;

                m_highlighted_tiles.insert(tile);
                auto marker = m_target_markers.find(tile);
                if (marker == m_target_markers.end()) {
                    if (!m_animated_sprite_renderer.hasSprite("target_marker"))
                        continue;
                    auto* sprite = m_animated_sprite_renderer.createSpriteInstance("target_marker");
                    if (!sprite)
                        continue;
                    sprite->setAnimation("pulse");
                    marker = m_target_markers.emplace(tile, sprite).first;
                }
                marker->second->updateInstance(glm::vec2(mapToScreenCoords(tile)), glm::u8vec4(255));
            }
        }
    }

    for (const auto& tile : previouslyHighlighted) {
        if (m_highlighted_tiles.contains(tile))
            continue;
        auto marker = m_target_markers.find(tile);
        if (marker != m_target_markers.end()) {
            m_animated_sprite_renderer.destroyInstance(marker->second);
            m_target_markers.erase(marker);
        }
    }

    return !previouslyHighlighted.empty() || !m_highlighted_tiles.empty();
}

void game_layer::useAbility(const std::string& name)
{
    if (!m_player.is_alive())
        return;
    // A new hotbar choice replaces any spell already waiting for a target.
    if (m_need_mouse_target)
        cancelTargeting();
    auto& app = core::application::get();
    const auto* ab = m_abilities.findAbility(name);
    if (!ab) {
        spdlog::warn("Hotbar asked for unknown ability '{}'.", name);
        return;
    }
    // Melee abilities would land on the player's own tile; they're used by moving into an enemy.
    if (ab->range <= 1 && ab->dmg_type != rl::damage_type::healing) {
        app.postMessage({ "ui_layer", fmt::format("Use {} by moving into an enemy.", ab->name) });
        return;
    }
    if (!rl::canPayAbilityCost(m_player, *ab)) {
        app.postMessage({ "ui_layer", fmt::format("Not enough resources to use {}.", ab->name) });
        return;
    }

    if (ab->range > 1) {
        m_need_mouse_target = true;
        m_selected_ability = ab;
        if (!m_crosshair_cursor)
            m_crosshair_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
        if (m_crosshair_cursor)
            SDL_SetCursor(m_crosshair_cursor);
        spdlog::debug("Targeting spell {}", m_selected_ability->name);
        float mx, my;
        app.getMouseState(mx, my);
        handleRangedTargeting(mx, my);
        return;
    }

    // Self-targeted, such as a heal.
    m_player_actions.push_back({ rl::player_action::type::cast, rl::effectiveLocation(m_player.get<location>()), ab });
}

/// Handle input events, update player position and recalculate map view matrix if needed.
/// @param evt The event to handle, must be an SDL_Event of type SDL_EVENT_KEY
bool game_layer::onEvent(const core::event& evt, bool swallowed)
{
    const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());

    if (swallowed || !e || !m_player.is_alive()) {
        return false;
    }

    // bool update_map{ false };

    if(e->type == SDL_EVENT_KEY_DOWN) {
        int x{ 0 };
        int y{ 0 };

        if(e->key.scancode == SDL_SCANCODE_W || e->key.scancode == SDL_SCANCODE_UP) {
            y -= 1;
        } else if(e->key.scancode == SDL_SCANCODE_S || e->key.scancode == SDL_SCANCODE_DOWN) {
            y += 1;
        } else if(e->key.scancode == SDL_SCANCODE_A || e->key.scancode == SDL_SCANCODE_LEFT) {
            x -= 1;
        } else if(e->key.scancode == SDL_SCANCODE_D || e->key.scancode == SDL_SCANCODE_RIGHT) {
            x += 1;
         } else if(e->key.scancode == SDL_SCANCODE_ESCAPE) {
            if(m_need_mouse_target) {
                // Cancel spell targeting mode.
                cancelTargeting();
            } else {
                // XXX Pause game and display game menu.
                // core::application::get().menu();
            }
        } else if (e->key.scancode == SDL_SCANCODE_PERIOD || e->key.scancode == SDL_SCANCODE_KP_PERIOD) {
            if (m_need_mouse_target)
                cancelTargeting();
            m_player_actions.push_back({ rl::player_action::type::wait });
            return true;
        }

        if(x == 0 && y == 0) {
            // didn't move.
            return false;
        }
        
        if(m_need_mouse_target) {
            // We are in targeting mode, but the player moved
            // so cancel targeting mode.
            cancelTargeting();
        }

        m_player_actions.push_back({ rl::player_action::type::move, { x, y } });
        return true;

    } else if (e->type == SDL_EVENT_MOUSE_MOTION) {
        if (m_need_mouse_target)
            handleRangedTargeting(e->motion.x, e->motion.y);
    } else if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {

        rl::map_location mloc;
        if(screenToMapCoords(e->button.x, e->button.y, mloc)) {
            spdlog::debug("Mouse button down at screen: {:02f}x{:02f}; map: {}x{}", e->button.x, e->button.y, mloc.x, mloc.y);
            spdlog::debug("Player at {}x{}", m_player.get<location>().cur_loc.x, m_player.get<location>().cur_loc.y);
        }

        if (m_need_mouse_target && e->button.button == SDL_BUTTON_RIGHT) {
            spdlog::debug("Cancelled targeting on right mouse click");
            cancelTargeting();
            return true;
        } else if (m_need_mouse_target && e->button.button == SDL_BUTTON_LEFT) {
            rl::map_location target_loc;
            if (screenToMapCoords(e->button.x, e->button.y, target_loc)) {
                if (!rl::canTarget(*m_map1, m_player.get<location>().cur_loc, target_loc, m_selected_ability->range))
                    return false;
                m_player_actions.push_back({ rl::player_action::type::cast, target_loc, m_selected_ability });
                cancelTargeting();
                return true;
            }
        }
    }

    return false;
}

void game_layer::onUpdate(double delta)
{
    for (auto& message : core::application::get().takeMessages("game_layer")) {
        if (const auto* use = std::any_cast<UseAbility>(&message.m_message))
            useAbility(use->name);
        else if (std::any_cast<RestartRun>(&message.m_message))
            restart();
        else
            spdlog::warn("game_layer: unknown message type {}", message.m_message.type().name());
    }

    // Process any signals generated.
    m_signal_queue.process();

    if (!m_player_actions.empty() && m_player.is_alive()) {
        const auto action = m_player_actions.front();
        m_player_actions.pop_front();
        const auto result = rl::takePlayerTurn(*m_map1, m_player, action, *m_abilities.getAbility("Attack"),
            m_entities, m_turn_count);
        if (result == rl::action_result::insufficient_resources) {
            core::application::get().postMessage({ "ui_layer",
                fmt::format("Not enough resources to use {}.", action.spell->name) });
        } else if (result == rl::action_result::spent_turn && action.kind == rl::player_action::type::wait) {
            core::application::get().postMessage({ "ui_layer", fmt::format("{} waits this turn.", m_player.get<stats>().name) });
        }
    }

    // Advance ECS first so movement/state are updated for this frame
    const bool progress = m_world.progress(static_cast<ecs_ftime_t>(delta));
    if(!progress) {
        log_throw("ECS progress failed, exiting.");
    }

    m_view = calcViewMatrix();
    m_mr->setView(m_view);

    m_mr->onUpdate(static_cast<float>(delta));

    // XXX should hide this behind a m_allow_file_edits and have a command line switch to enable.
    auto changed_files = m_file_notifier.files_changed();
    for(const auto& fn : changed_files) {
        if(fn.m_name == "test.wren" && (fn.m_flags & changed_file::mask::file_modified) == changed_file::mask::file_modified) {
            spdlog::info("XXX file changed {} {}", fn.m_name, fn.m_flags);
            auto script = tr::resource::load("test.wren");
            WrenInterpretResult result = wrenInterpret(m_vm.get(), "test.wren", script.c_str());

            switch (result) {
                case WREN_RESULT_COMPILE_ERROR: spdlog::error("Compile Error!");  break;
                case WREN_RESULT_RUNTIME_ERROR: spdlog::error("Runtime Error!");  break;
                case WREN_RESULT_SUCCESS:       spdlog::info("Success!");        break;
            }
        }
    }

    // Update sprites against the completed movement and visibility for this frame.
    for (auto entity : m_entities) {
        if (!entity.is_alive())
            continue;
        auto* sprite = entity.get<renderable>().sprite;
        if (!sprite)
            continue;
        const auto& loc = entity.get<location>();
        const bool visible = entity == m_player || m_map1->isVisible(loc.cur_loc);
        sprite->setVisible(visible);
        if (!visible)
            continue;

        const float visibility = entity == m_player ? 1.0f : m_map1->visibility(loc.cur_loc.x, loc.cur_loc.y);

        const auto brightness = static_cast<uint8_t>(255 * visibility);
        glm::u8vec4 color(brightness, brightness, brightness, 255);

        // Apply hurt animation flash (higher priority than targeting)
        if (entity.has<hurt_animation>()) {
            const auto& hurt = entity.get<hurt_animation>();
            // Quick flash that fades over duration - use sine for smooth pulsing
            float t = glm::clamp(hurt.timer / hurt.duration, 0.0f, 1.0f);
            float intensity = std::sin((1.0f - t) * 3.14159f); // 1->0 over duration

            // Tint red by reducing G/B channels based on intensity
            uint8_t gb = static_cast<uint8_t>(255.0f * (1.0f - 0.85f * intensity));
            color = glm::u8vec4(255, gb, gb, 255);
        } else if (m_need_mouse_target && m_highlighted_tiles.contains(loc.cur_loc)) {
            // Apply flashing red tint using sine wave (period ~0.5 seconds)
            float flash = (std::sin(m_target_flash_time * 12.0f) + 1.0f) * 0.5f; // 0.0 to 1.0
            uint8_t red = 255;
            uint8_t other = static_cast<uint8_t>(255 * (1.0f - flash * 0.7f)); // Darken green/blue by up to 70%
            color = glm::u8vec4(red, other, other, 255);
        }

        sprite->updateInstance(entity.get<movement_animation>().position, color);
    }

    // Remove unalive enemies
    m_entities.erase(std::remove_if(m_entities.begin(), m_entities.end(), [](const auto& enemy) {
        return !enemy.is_alive();
    }), m_entities.end());


    // Process animation signals (e.g., animation finished)
    if(m_player.is_alive() && m_player.has<renderable>()) {
        auto* sprite = m_player.get<renderable>().sprite;
        if(sprite) {
            sprite->onAnimationFinished.process();
        }
    }
    
    // Run update on animated sprites after ECS progress, since we may have changed animation during the ECS update.
    // XXX don't need to set these every frame, only when they change.
    m_animated_sprite_renderer.setProjection(m_camera);
    m_animated_sprite_renderer.setView(m_view);
    m_animated_sprite_renderer.onUpdate(static_cast<float>(delta));

    // Update target flash timer for red tint effect
    if(m_need_mouse_target && !m_highlighted_tiles.empty()) {
        m_target_flash_time += static_cast<float>(delta);
    } else {
        m_target_flash_time = 0.0f;
    }
}

void game_layer::onRender()
{
    auto& gfx = core::application::get().getGraphics();

    gfx.enableAlphaBlending(true);

    gfx.setViewport(glm::ivec2(0), m_drawable_map_size);
    m_mr->onRender();

    
    m_animated_sprite_renderer.onRender();

    // if(m_map_model_changed) {
    //     m_sdf_shader->apply();
    //     m_sdf_shader->setUniform(m_mr_model_id, m_map_model, sizeof(m_map_model));
    //     m_map_model_changed = false;
    // }

    // graphics.enableAlphaBlending(true);
    // m_map_sb->render(m_sdf_shader);

    // m_no_alpha_blend_ct->apply();
    // m_sb_entities->begin();
    // m_sb_entities->reserve(m_enemies.size() + 1);
    // for(const auto& enemy : m_enemies) {
    //     if(enemy.is_alive()) {
    //         auto visibility = m_map1.visibility(enemy.get<rl::map_location>().x, enemy.get<rl::map_location>().y);
    //         glm::u8vec4 color = enemy.get<drawable>().color;
    //         color.a = static_cast<uint8_t>(static_cast<float>(color.a) * visibility);
    //         if(visibility > 0.0f) {
    //             m_square_font.draw(
    //                 *m_sb_entities, 
    //                 enemy.get<rl::map_location>().x * m_square_font.pixel_scale(), 
    //                 enemy.get<rl::map_location>().y * m_square_font.pixel_scale(), 
    //                 m_font_pixel_size, 
    //                 enemy.get<drawable>().glyph, 
    //                 enemy.get<drawable>().color
    //             );
    //         }
    //     }
    // }

    // if(m_player.is_alive()) {
    //     m_square_font.draw(
    //         *m_sb_entities, 
    //         m_player.get<rl::map_location>().x * m_square_font.pixel_scale(), 
    //         m_player.get<rl::map_location>().y * m_square_font.pixel_scale(), 
    //         m_font_pixel_size, 
    //         m_player.get<drawable>().glyph, 
    //         m_player.get<drawable>().color
    //     );
    // }

    // m_sb_entities->render(m_sdf_shader);

}
