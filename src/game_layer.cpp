#include <deque>

#include <SDL3/SDL_events.h>
#include <spdlog/spdlog.h>

#include <glm/gtc/type_ptr.hpp>

#include <core_util.h>
#include <tr/resource.h>

#include "rl/rl_map.h"

#include "application.h"
#include "tr/tr_camera.h"
#include "game_layer.h"
#include "rng.h"
#include "dice.h"

#include "components/harmable.h"
#include "components/inventory.h"
#include "components/mana.h"
#include "components/stamina.h"
#include "components/stats.h"

#include "spell_particles.h"

/// Player tag component.
struct player_controlled{ };

/// AI controlled tag component.
struct ai_controlled{ };

/// Tag to indicate an entity is to take an action  this turn.
struct action_intent{ };

// XXX Consider some sort of faction system.
struct allegiance
{
    enum class reaction {
        hostile,
        friendly,
        neutral
    };
    std::map<std::string, reaction> reactions;
};

struct direction_intent
{
    int x;
    int y;
};

struct perceptive
{
    int sight_radius;
    int max_sight_radius;
    int hearing_radius;
};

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

struct lootable 
{
    uint64_t amount;
    uint32_t experience;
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

struct location
{
    /// Current (actual) position of the entity in map co-ordinates.
    rl::map_location cur_loc{ 0, 0 };
    /// Current interpolated position for rendering.
    glm::vec3 position{ 0.0f };
    /// Previous position of the entity in map co-ordinates.
    rl::map_location pre_loc{ 0, 0 };
    /// Queue of moves for the entity to make.
    std::deque<rl::map_location> move_queue;
    /// Progress of interpolation between previous location and new location. Values range from 0.0 to 1.0.
    float progress{ 0.0f };
    /// Number of tiles per second the entity moves.
    float movement_speed{ 5.0f };
    /// Is the entity currently moving?
    bool is_moving{ false };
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

bool game_layer::screenToMapCoords(int mouse_x, int mouse_y, rl::map_location& loc)
{
    (void) loc;
    const bool in_content_area 
        = mouse_x >= m_content_rect.x && mouse_x <= m_content_rect.z
        && mouse_y >= m_content_rect.y && mouse_y <= m_content_rect.w;

    if(in_content_area) {
        const float tile_width = m_mr->getTileWidth();
        const float tile_height = m_mr->getTileHeight();
        const float mx = (mouse_x - m_content_rect.x + m_map_offset.x) / tile_width;
        const float my = (mouse_y - m_content_rect.y + m_map_offset.y) / tile_height;

        loc.x = static_cast<rl::location_t>(mx);
        loc.y = static_cast<rl::location_t>(my);
    }

    return in_content_area;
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

int GetDiceValue(const nlohmann::json& j)
{
    if(j.is_number_integer()) {
        return j.get<int>();
    } else if(j.is_string()) {
        return dice::roll(j.get<std::string_view>());
    } else {
        log_throw("Invalid dice value in JSON: must be integer or dice string.");
    }
}

bool CheckAbilityCost(flecs::entity& entity, const rl::ability* ability)
{
    switch(ability->cst_type) {
        case rl::cost_type::none: {
            log_throw("Ability {} has no cost type!", ability->name);
        }
        case rl::cost_type::mana: {
            if(entity.has<mana>()) {
                auto& m = entity.get_mut<mana>();
                if(m.cur_mana >= ability->base_cost) {
                    return true;
                }
            }
            break;
        }
        case rl::cost_type::stamina: {
            if(entity.has<stamina>()) {
                auto& s = entity.get_mut<stamina>();
                if(s.cur_stamina >= ability->base_cost) {
                    return true;
                }
            }
            break;
        }

        case rl::cost_type::health: {
            return true;
        }
    }
    return false;
}


bool PayAbilityCost(flecs::entity& entity, const rl::ability* ability)
{
    switch(ability->cst_type) {
        case rl::cost_type::none: {
            log_throw("Ability {} has no cost type!", ability->name);
        }
        case rl::cost_type::mana: {
            if(entity.has<mana>()) {
                auto& m = entity.get_mut<mana>();
                if(m.cur_mana >= ability->base_cost) {
                    m.cur_mana -= ability->base_cost;
                } else {
                    // Spell not castable.
                    return false;
                }
            } else {
                // Entity can't pay the cost.
                spdlog::warn("Entity {} tried to use ability {} but has no mana!", 
                    entity.get<stats>().name, 
                    ability->name
                );
                return false;
            }
            break;
        }
        case rl::cost_type::stamina: {
            if(entity.has<stamina>()) {
                auto& s = entity.get_mut<stamina>();
                if(s.cur_stamina >= ability->base_cost) {
                    s.cur_stamina -= ability->base_cost;
                } else {
                    // Ability not useable.
                    return false;
                }
                // XXX zero stamina should give an exhausted condition or something.
            } else {
                // Entity can't pay the cost.
                spdlog::warn("Entity {} tried to use ability {} but has no stamina!", 
                    entity.get<stats>().name, 
                    ability->name
                );
                return false;
            }
            break;
        }

        case rl::cost_type::health: {
            if(entity.has<harmable>()) {
                auto& h = entity.get_mut<harmable>();
                h.cur_hp -= ability->base_cost;
                if(h.cur_hp < 0) {
                    h.cur_hp = 0;
                    entity.destruct();
                    // Post UI log message event.
                    core::application::get().postMessage({
                        "ui_layer", 
                        fmt::format("{} kills themselves in a suicidal attack!", std::string_view{ entity.get<stats>().name })
                    });
                }
            } else {
                // Entity can't pay the cost, fizzle the ability.
                spdlog::warn("Entity {} tried to use ability {} but is not harmable!", 
                    entity.get<stats>().name, 
                    ability->name
                );
                // entities which aren't harmable don't pay health costs and the ability still succeeds.
                return true;
            }
            break;
        }
    }
    return true;
}

/// Is b an enemy of a?
bool is_enemy(flecs::entity a, flecs::entity b)
{
    if(b.has<stats>()) {
        if(a.has<allegiance>()) {
            auto& reactions = a.get<allegiance>().reactions;
            auto it = reactions.find(b.get<stats>().race);
            if(it != reactions.end()) {
                if(it->second == allegiance::reaction::hostile) {
                    return true;
                } else {
                    return false;
                }
            }
        }
        // Return true by default, i.e. hostile is the default.
        return true;
    }
    // if the entity does not have a race, then not an enemy
    // this stops hostile attacks against dropped items.
    return false;
}

// void game_layer::combatSystem(flecs::iter& it)
// {
//     while(it.next()) {
//         auto intents = it.field<combat_intent>(0);
//         for(auto i : it) {
//             auto target = it.entity(i);
//             auto& intent = intents[i];

//             if(target.has<harmable>() && target.get<harmable>().cur_hp > 0) {
//                 // Check if attacker is valid and alive
//                 if(intent.attacker.is_alive()) {
//                     auto& target_health = target.get_mut<harmable>();
//                     if (target_health.cur_hp > 0) {

//                         // Simple damage resolution
//                         target_health.cur_hp -= intent.result.damage;

//                         std::string attack_type_str;
//                         switch(intent.ability->dmg_type) {
//                             case rl::damage_type::none:      log_throw("Ability {} has no damage type!", intent.ability->name);
//                             case rl::damage_type::physical:  attack_type_str = "hits"; break;
//                             case rl::damage_type::arcane:    [[fallthrough]];
//                             case rl::damage_type::fire:      [[fallthrough]];
//                             case rl::damage_type::ice:       [[fallthrough]];
//                             case rl::damage_type::lightning: attack_type_str = fmt::format("casts {}", intent.ability->name); break;
//                             case rl::damage_type::poison:    attack_type_str = "poisons"; break;
//                             case rl::damage_type::healing:   attack_type_str = "heals"; break;
//                             case rl::damage_type::slashing:  attack_type_str = "slashes"; break;
//                             case rl::damage_type::piercing:  attack_type_str = "pierces"; break;
//                             case rl::damage_type::blunt:     attack_type_str = "bludgeons"; break;
//                         }

//                         std::string damage_msg = fmt::format(
//                             "{} {} on {} for {} damage.", 
//                             intent.attacker.get<stats>().name, 
//                             attack_type_str,
//                             target.get<stats>().name, 
//                             intent.result.damage
//                         );
//                         spdlog::debug("XXX {}", damage_msg);

//                         core::application::get().postMessage({ "ui_layer", damage_msg });

//                         // Handle death
//                         if (target_health.cur_hp <= 0) {
//                             // Post UI log message event.
//                             core::application::get().postMessage({
//                                 "ui_layer", 
//                                 fmt::format("{} is killed.", std::string_view{ target.get<stats>().name })
//                             });
                            
//                             // Remove animated sprites for unalive enemies.
//                             // Play death animation then remove sprite?
//                             m_animated_sprite_renderer.destroyInstance(target.get<renderable>().sprite);

//                             // Remove entity from the world
//                             target.destruct();
//                         }
//                     }
//                 }
//             } else if(intent.ability->cst_type == rl::cost_type::mana && intent.ability->range > 0) {
//                 // Still pay the cost of a ranged attack aoe even if the target is dead.
//                 if(intent.attacker.has<mana>()) {
//                     auto& m = intent.attacker.get_mut<mana>();
//                     m.cur_mana -= intent.ability->base_cost;
//                     if(m.cur_mana < 0) {
//                         m.cur_mana = 0;
//                     } else {
//                         // Entity can't pay the cost, fizzle the ability.
//                         spdlog::warn("Entity {} tried to use ability {} but has no mana!", 
//                             intent.attacker.get<stats>().name, 
//                             intent.ability->name
//                         );
//                     }
//                 }
//             }
//             // Remove the combat intent from the target
//             target.remove<combat_intent>();
//         }
//     }
// }

void game_layer::combatSystem3(flecs::entity e, harmable& target_health, combat_intent& intent)
{
    if(target_health.cur_hp > 0) {
        // Check if attacker is valid and alive
        if(intent.attacker.is_alive()) {
            if (target_health.cur_hp > 0) {

                // Simple damage resolution
                target_health.cur_hp -= intent.result.damage;
                
                // Trigger hurt animation
                if(!e.has<hurt_animation>()) {
                    e.add<hurt_animation>();
                    // Start playing a hurt animation
                    if(e.has<renderable>()) {
                        e.get_mut<renderable>().sprite->setAnimation("hurt");
                    }
                } else {
                    // Reset timer if already hurting
                    e.get_mut<hurt_animation>().timer = 0.0f;
                }

                std::string attack_type_str;
                switch(intent.ability->dmg_type) {
                    case rl::damage_type::none:      log_throw("Ability {} has no damage type!", intent.ability->name);
                    case rl::damage_type::physical:  attack_type_str = "hits"; break;
                    case rl::damage_type::arcane:    [[fallthrough]];
                    case rl::damage_type::fire:      [[fallthrough]];
                    case rl::damage_type::ice:       [[fallthrough]];
                    case rl::damage_type::lightning: attack_type_str = fmt::format("casts {}", intent.ability->name); break;
                    case rl::damage_type::poison:    attack_type_str = "poisons"; break;
                    case rl::damage_type::healing:   attack_type_str = "heals"; break;
                    case rl::damage_type::slashing:  attack_type_str = "slashes"; break;
                    case rl::damage_type::piercing:  attack_type_str = "pierces"; break;
                    case rl::damage_type::blunt:     attack_type_str = "bludgeons"; break;
                }

                std::string damage_msg = fmt::format(
                    "{} {} on {} for {} damage.", 
                    intent.attacker.get<stats>().name, 
                    attack_type_str,
                    e.get<stats>().name, 
                    intent.result.damage
                );

                core::application::get().postMessage({ "ui_layer", damage_msg });

                // Handle death
                if (target_health.cur_hp <= 0) {
                    // Post UI log message event.
                    core::application::get().postMessage({
                        "ui_layer", 
                        fmt::format("{} is killed.", std::string_view{ e.get<stats>().name })
                    });
                    
                    // Remove animated sprites for unalive enemies.
                    // Play death animation then remove sprite?
                    if(e.has<renderable>()) {
                        auto& rend = e.get_mut<renderable>();
                        if(rend.sprite) {
                            m_animated_sprite_renderer.destroyInstance(rend.sprite);
                            rend.sprite = nullptr;
                        }
                    }

                    // Remove entity from the world
                    e.destruct();
                }
            }
        }
    } else if(intent.ability->cst_type == rl::cost_type::mana && intent.ability->range > 0) {
        // Still pay the cost of a ranged attack aoe even if the target is dead.
        if(intent.attacker.has<mana>()) {
            auto& m = intent.attacker.get_mut<mana>();
            m.cur_mana -= intent.ability->base_cost;
            if(m.cur_mana < 0) {
                m.cur_mana = 0;
            } else {
                // Entity can't pay the cost, fizzle the ability.
                spdlog::warn("Entity {} tried to use ability {} but has no mana!", 
                    intent.attacker.get<stats>().name, 
                    intent.ability->name
                );
            }
        }
    }

    // Remove the combat intent
    e.remove<combat_intent>();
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

using WrenForeignClassMap = std::map<std::string, WrenForeignClassMethods>;
WrenForeignClassMap& GetBoundForeignClasses()
{
    static WrenForeignClassMap boundForeignClasses;
    return boundForeignClasses;
}

using WrenForeignMethodMap = std::map<std::string, WrenForeignMethodFn>;
WrenForeignMethodMap& GetBoundForeignMethods()
{
    static WrenForeignMethodMap boundForeignMethods{{
        "worldWorldregisterComponent(_)", [](WrenVM* vm) {
            // Get the component name from slot 1.
            const char* component_name = wrenGetSlotString(vm, 1);
            spdlog::info("Registering component: {}", component_name);
            // XXX Register the component with the ECS.
        }}
    };
    return boundForeignMethods;
}

WrenForeignClassMethods game_layer::wrenBindForeignClassFn(WrenVM* vm, const char* module, const char* className)
{
    (void) vm;   
    std::string identifier{ module };
    identifier += className;
    auto it = GetBoundForeignClasses().find(identifier);
    if(it != GetBoundForeignClasses().end()) {
        return it->second;
    }
    return WrenForeignClassMethods{ nullptr, nullptr };
}

WrenForeignMethodFn game_layer::wrenBindForeignMethodFn(WrenVM* vm, const char* module, const char* className, bool isStatic, const char* signature)
{
    (void) vm;
    (void) isStatic;
    (void) signature;

    std::string identifier{ module };
    identifier += className;
    identifier += signature;
    auto it = GetBoundForeignMethods().find(identifier);
    if(it != GetBoundForeignMethods().end()) {
        return it->second;
    }
    return WrenForeignMethodFn{ nullptr };
}

WrenLoadModuleResult game_layer::wrenLoadModuleFn(WrenVM* vm, const char* name)
{
    (void) vm;
    WrenLoadModuleResult result;
    auto filename = std::string(name) + ".wren";
    // A unique_ptr won't work because the lambda capture can't be converted to a C function pointer.
    std::string* script = new std::string(tr::resource::load(filename));
    result.source = script->c_str();
    result.userData = reinterpret_cast<void*>(script);
    result.onComplete = [](WrenVM* vm, const char* name, WrenLoadModuleResult result) {
        (void) vm;
        (void) name;
        (void) result;
        std::string* script = reinterpret_cast<std::string*>(result.userData);
        delete script;
    };
    return result;
}

WrenVM* game_layer::createWrenVM()
{
    WrenConfiguration config;
    wrenInitConfiguration(&config);
    config.writeFn = &game_layer::wrenWriteFn;
    config.errorFn = &game_layer::wrenErrorFn;
    config.bindForeignClassFn = &game_layer::wrenBindForeignClassFn;
    config.bindForeignMethodFn = &game_layer::wrenBindForeignMethodFn;
    config.loadModuleFn = &game_layer::wrenLoadModuleFn;
    config.userData = this;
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
    static glm::vec3 screen_pos{ 0.0f };
    if(m_player.is_alive()) {
        screen_pos = m_player.get<location>().position;
    }

    const float map_width_px = m_map1->getWidth() * m_mr->getTileWidth();
    const float map_height_px = m_map1->getHeight() * m_mr->getTileHeight();
    const float content_width = m_content_rect.z - m_content_rect.x;
    const float content_height = m_content_rect.w - m_content_rect.y;

    if(map_width_px < content_width) {
        // Map is smaller than content rect width, center it.
        screen_pos.x = (map_width_px - content_width) / 2.0f;
    } else {
        const float map_w = map_width_px - content_width;
        screen_pos.x = glm::clamp(screen_pos.x - content_width / 2.0f, m_content_rect.x, map_w);
    }
    if(map_height_px < content_height) {
        // Map is smaller than content rect height, center it.
        screen_pos.y = (map_height_px - content_height) / 2.0f;
    } else {
        const float map_h = map_height_px - content_height;
        screen_pos.y = glm::clamp(screen_pos.y - content_height / 2.0f, m_content_rect.y, map_h);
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

        ecs_component_desc_t desc{
            .type = {
                .size = static_cast<ecs_size_t>(size),
                .alignment = static_cast<ecs_size_t>(alignof(std::max_align_t)),
                .name = name.c_str(),
            }
        };

        ecs_component_init(m_world, &desc);
        spdlog::info("Registered component: {} (size: {}, alignment: {})", 
            name, 
            desc.type.size,
            desc.type.alignment
        );
    }
}

flecs::entity game_layer::createEntityFromPrefab(const std::string& prefab_name)
{
    auto it = m_prefabs.find(prefab_name);
    if(it == m_prefabs.end()) {
        log_throw("Prefab entity {} not found!", prefab_name);
    }
    return m_world.entity().is_a(it->second);
}

game_layer::game_layer(std::string_view name, const nlohmann::json& game_data)
    : core::layer(name)
    , m_game_data(game_data)
    , m_vm(createWrenVM(), wrenFreeVM)
{
    m_file_notifier.watch(tr::resource::get_resource_path());

    m_animated_sprite_renderer.createSprite("player", game_data["player"]["render"]);
    auto player_sprite_instance = m_animated_sprite_renderer.createSpriteInstance("player");
    player_sprite_instance->setAnimation("idle-east");
    
    // Connect animation finished signal to switch back to idle
    player_sprite_instance->onAnimationFinished.connect([player_sprite_instance](const std::string&) {
        player_sprite_instance->setAnimation("idle-east");
    });

    if(!game_data.contains("script")) {
        log_throw("Game data missing 'script' entry!");
    }
    auto script_name = game_data["script"].get<std::string>();
    auto script = tr::resource::load(script_name);
    // Store the stem persistently to avoid dangling pointer to temporary .c_str()
    std::string module_str = tr::resource::get_stem(script_name);

    WrenInterpretResult result = wrenInterpret(m_vm.get(), module_str.c_str(), script.c_str());

    // Load the class into slot 0.
    wrenEnsureSlots(m_vm.get(), 2);
    wrenGetVariable(m_vm.get(), module_str.c_str(), "Game", 0);
    WrenHandle* gameClass = wrenGetSlotHandle(m_vm.get(), 0);
    WrenHandle* method = wrenMakeCallHandle(m_vm.get(), "init(_)");

    // args if any would go here.
    wrenSetSlotHandle(m_vm.get(), 0, gameClass);
    //wrenSetSlotHandle(m_vm.get(), 1, m_world);

    wrenCall(m_vm.get(), method);

    // WrenType returnType = wrenGetSlotType(m_vm.get(), 0);
    // spdlog::info("Wren init() return type: {}", static_cast<int>(returnType));
    // assert(returnType == WREN_TYPE_NUM);
    // double res = wrenGetSlotDouble(m_vm.get(), 0);

    wrenReleaseHandle(m_vm.get(), method);
    wrenReleaseHandle(m_vm.get(), gameClass);

    switch(result) {
        case WREN_RESULT_COMPILE_ERROR: spdlog::error("Script compile Error!");     break;
        case WREN_RESULT_RUNTIME_ERROR: spdlog::error("Script runtime Error!");     break;
        case WREN_RESULT_SUCCESS:       spdlog::info("Script compile success!");    break;
    }

    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////
    // RL TESTING
    
    nlohmann::json map_control = tr::resource::load_json("map.json");
    m_map1 = std::make_shared<rl::dungeon_map>();
    m_map1->generate(map_control);
    //m_map1->generateArena(map_control.value("width", 128), map_control.value("height", 128));
    // m_map1->generateArena(10, 10);
    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////

    m_mr = std::make_unique<map_render2>(m_map1, game_data["map"]["render"]);

    // Optional: load targeting marker sprite if provided
    if(m_game_data.contains("targeting") && m_game_data["targeting"].contains("render")) {
        m_animated_sprite_renderer.createSprite("target_marker", m_game_data["targeting"]["render"]);
    }

    // Load abilities.
    m_abilities.load(m_game_data);
    // Load items
    m_items.load(m_game_data);

    // Grab a random name for the player. XXX In practice we should get this from a character creation screen.
    std::string player_name{ "Nameless Hero" };
    if(game_data.contains("names") 
        && game_data["names"].contains("male") 
        && game_data["names"]["male"].contains("fixed")
        && game_data["names"]["male"]["fixed"].is_array()) {
        auto& male_names = game_data["names"]["male"]["fixed"];
        const size_t index = static_cast<size_t>(rng::randomize(0, male_names.size() - 1));
        player_name = male_names[index].get<std::string>();
    }

    auto player_spawn = m_map1->getSpawnPoints().front();
    auto player_spawn_screen = mapToScreenCoords(player_spawn);
    m_entities.emplace_back(m_world.entity("Player")
        .set<location>({ player_spawn, mapToScreenCoords(player_spawn), player_spawn })
        .set<harmable>({ 50, 50 })
        .set<mana>({ 100, 100 })
        .set<stamina>({ 100, 100 })
        .set<inventory>({})
        .add<player_controlled>()
        .set<stats>({ player_name, 18.0f, 10, 10, 10, 10, 10, 10, 0, 5.0f, "Human" })
        .set<perceptive>({ 2, 5, 3 })
        .set<renderable>({ player_sprite_instance })
    );
    m_player = m_entities.back();
    spdlog::debug("Spawning player at tile position {}x{}, screen space: ({}, {}, {})", player_spawn.x, player_spawn.y, player_spawn_screen.x, player_spawn_screen.y, player_spawn_screen.z);

    if(!m_game_data.contains("mobs")) {
        log_throw("No mobs defined in game data!");
    }
    // Iterate over all defined mobs and create prefab entities.
    for(const auto& [name, data] : m_game_data["mobs"].items()) {
        if(!data.contains("tags")) {
            log_throw("Mob {} has no tags defined!", name);
        }

        const int health_value = GetDiceValue(data["tags"]["harmable"]);
        const int stam_value = GetDiceValue(data["tags"]["stamina"]);
        const int mana_value = GetDiceValue(data["tags"]["mana"]);

        // XXX process iventory items here.

        std::vector<rl::item> items;
        if(data["tags"].contains("inventory")) {
            for(const auto& item_entry : data["tags"]["inventory"]) {
                const std::string item_name{ item_entry.value("item", "") };
                const int quantity{ item_entry.value("quantity", 1) };
                const bool equipped{ item_entry.value("equipped", false) };
                if(item_name.empty()) {
                    log_throw("Mob {} has an inventory item with no name!", name);
                }
                spdlog::info("Mob {} has inventory item: {} x{}", name, item_name, quantity);
                // XXX actually add the item to the mob's inventory.
                items.emplace_back(m_items.getItem(item_name));
                items.back().quantity = quantity;
                items.back().equipped = equipped;
            }
        }

        auto mob_entity = m_world.prefab()
            .set<harmable>({ health_value, health_value })
            .set<mana>({ mana_value, mana_value })
            .set<stamina>({ stam_value, stam_value })
            .set<inventory>({ items })
            .add<ai_controlled>()
            .set<stats>({
                name,
                2.0f,
                data["tags"]["stats"].value("strength", 10),
                data["tags"]["stats"].value("dexterity", 10),
                data["tags"]["stats"].value("constitution", 10),
                data["tags"]["stats"].value("intelligence", 10),
                data["tags"]["stats"].value("wisdom", 10),
                data["tags"]["stats"].value("charisma", 10),
                data["tags"]["stats"].value("experience", 0),
                data["tags"]["stats"].value("movement_speed", 1.0f),
            })
            .set<perceptive>({
                data["tags"]["perceptive"].value("sight_range", 3),
                data["tags"]["perceptive"].value("max_sight_radius", 5),
                data["tags"]["perceptive"].value("hearing_range", 3),
            })
        ;
        mob_entity.set_name(name.c_str());

        // Set allegiance based on tags. N.B. hostile is the default for anything not specified.
        allegiance groups;
        if(data["tags"].contains("friendly")) {
            if(!data["tags"]["friendly"].is_array()) {
                log_throw("Mob {} friendly tag is not an array!", name);
            }
            for(auto& item : data["tags"]["friendly"].items()) {
                groups.reactions.emplace(std::make_pair(item.value(), allegiance::reaction::friendly));
            }
        }
        if(data["tags"].contains("neutral")) {
            if(!data["tags"]["neutral"].is_array()) {
                log_throw("Mob {} neutral tag is not an array!", name);
            }
            for(auto& item : data["tags"]["neutral"].items()) {
                groups.reactions.emplace(std::make_pair(item.value(), allegiance::reaction::neutral));
            }
        }
        if(data["tags"].contains("hostile")) {
            if(!data["tags"]["hostile"].is_array()) {
                log_throw("Mob {} hostile tag is not an array!", name);
            }
            for(auto& item : data["tags"]["hostile"].items()) {
                groups.reactions.emplace(std::make_pair(item.value(), allegiance::reaction::hostile));
            }
        }
        if(!groups.reactions.empty()) {
            mob_entity.set<allegiance>(groups);
        }

        // mob_entity.set_name(name.c_str());
        // ecs_component_desc_t desc{ 
        //     .type = {
        //         .size = static_cast<ecs_size_t>(sizeof(harmable)),
        //         .alignment = static_cast<ecs_size_t>(alignof(harmable)),
        //         .name = "harmable2",
        //     }
        // };

        // ecs_entity_t my_new_component = ecs_component_init(m_world, &desc);
        // ecs_add_id(m_world, mob_entity, my_new_component); 
        // void *ptr = ecs_get_mut_id(m_world, mob_entity, my_new_component);
        // spdlog::info("New component id: {}, ptr: {}", my_new_component, (uintptr_t)ptr);
        // ((harmable*) ptr)->cur_hp = GetDiceValue(data["tags"]["harmable"]["health"]);
        // ((harmable*) ptr)->max_hp = GetDiceValue(data["tags"]["harmable"]["health"]);

        if(data["tags"].contains("lootable")) {
            const auto& lootable_type = data["tags"]["lootable"]["type"];
            uint64_t multiplier{ 0 };
            if(lootable_type.is_string()) {
                if(lootable_type.get<std::string>() == "copper") {
                    multiplier = 1;
                } else if(lootable_type.get<std::string>() == "silver") {
                    multiplier = 10;
                } else if(lootable_type.get<std::string>() == "gold") {
                    multiplier = 100;
                } else if(lootable_type.get<std::string>() == "platinum") {
                    multiplier = 1000;
                } else {
                    log_throw("Unknown lootable type string: {}", lootable_type.get<std::string>());
                }
            }

            const uint32_t experience = GetDiceValue(data["tags"]["lootable"]["experience"]);

            mob_entity.set<lootable>({ static_cast<uint64_t>(GetDiceValue(data["tags"]["lootable"]["quantity"])) * multiplier, experience });

            if(!data.contains("render")) {
                log_throw("Mob {} has no render data!", name);
            }
            // Add a sprite based on render data.
            m_animated_sprite_renderer.createSprite(name, data["render"]);

            m_prefabs[name] = mob_entity;
        }
    }

    // XXX we need to store the prefab entity somewhere!
    // and load entities from json.
    // maybe we have a "entity_manager" class that handles this?

    // This creates a pre-fab entity for goblins.
    // We can then spawn multiple goblins by creating new entities
    // auto goblin = m_world.entity("Goblin")
    //     .set<rl::map_location>({ 0, 0 })
    //     .set<harmable>({ 30, 30 })
    //     .set<inventory>({})
    //     .set<stats>({ "goblin", 10, 10, 10, 10, 10, 10 })
    //     .set<perceptive>({ 5, 10 })
    // ;

    std::vector<std::string> goblin_names = {
        "og", 
        "brear",
        "chiarx",
        "klobs",
        "gnearm",
        "buvnork",
        "pluisrielb",
        "draamrold",
        "fieskulb",
        "slenzies",
    };

    // XXX we should directly spawn mobs/player into the map, that would make
    // finding a non-conflicting spawn point easier.
    // We should also have a better way to ensure no conflicts.

    constexpr size_t enemy_count = 10;
    for(size_t n = 0; n < enemy_count; ++n) {
        rl::map_location new_spawn_point;
        // Check to make sure new spawn point is not the 
        // player's location or another enemy's location.
        do {
            new_spawn_point = m_map1->getMobSpawnPoint();
            bool conflict{ false };
            if(new_spawn_point == m_player.get<location>().cur_loc) {
                conflict = true;
            } else {
                for(const auto& e : m_entities) {
                    if(new_spawn_point == e.get<location>().cur_loc) {
                        conflict = true;
                        break;
                    }
                }
            }
            if(!conflict) {
                break;
            }
        } while(true);

        auto sprite_ref = m_animated_sprite_renderer.createSpriteInstance("Goblin Warrior");
        sprite_ref->setAnimation("idle-east");
        m_entities.emplace_back(m_world.entity()
            .is_a(createEntityFromPrefab("Goblin Warrior"))
            .set_auto_override<location>({ new_spawn_point, mapToScreenCoords(new_spawn_point), new_spawn_point })
            .set<renderable>({ sprite_ref })
        );
        auto& name = m_entities.back().get_mut<stats>().name;
        name = goblin_names[n];

        spdlog::info("Enemy at {}, {}", m_entities.back().get<location>().cur_loc.x, m_entities.back().get<location>().cur_loc.y);
    }

    // auto orc_sprite_ref = m_animated_sprite_renderer.createSpriteInstance("Orc");
    // orc_sprite_ref->setAnimation("idle-east");
    // auto orc_spawn_point = rl::map_location{ 5, 5 }; // m_map1->getMobSpawnPoint();
    // m_entities.emplace_back(m_world.entity()
    //     .is_a(createEntityFromPrefab("Orc"))
    //     .set_auto_override<location>({ orc_spawn_point, mapToScreenCoords(orc_spawn_point), orc_spawn_point })
    //     .set<renderable>({ orc_sprite_ref })
    // );

    // m_world_items.emplace_back(m_world.entity("Wand")
    //     .set<collectible>({ m_items.getItem("Wand") })
    //     .set<glm::u8vec4>({ 128, 0, 128, 255 })
    // );

    // Setup systems.
    m_world.system<harmable, combat_intent>("CombatSystem").each([this](flecs::entity e, harmable& harm, combat_intent& intent) { 
        this->combatSystem3(e, harm, intent);
        this->m_ui_update = true;
    });
    m_world.system<location, const direction_intent>("MovementSystem").kind(flecs::OnUpdate).each([this](flecs::entity e, location& loc, const direction_intent& intent) {
        // Calculate new location from the last queued move (or cur_loc if empty)
        // This allows rapid tapping to queue moves that chain from each other
        const rl::map_location base_loc = loc.move_queue.empty() ? loc.cur_loc : loc.move_queue.back();
        rl::map_location new_loc{ base_loc.x + intent.x, base_loc.y + intent.y };

        // Check that new location is walkable and not blocked by an entity.
        if(m_map1->isWalkable(new_loc.x, new_loc.y)) {

            // spdlog::info("Entity {} moving to {}, {}", e.id(), new_loc.x, new_loc.y);

            bool move_blocked{ false };

            // are we walking into an entity?
            for(auto& other : this->m_entities) {
                if(other.is_alive() && e.id() != other.id() && other.has<location>()) {
                    // Check against the final destination of the other entity (last queued or current)
                    const auto& other_loc = other.get<location>();
                    const rl::map_location other_dest = other_loc.move_queue.empty() ? other_loc.cur_loc : other_loc.move_queue.back();
                    if(other_dest.x == new_loc.x && other_dest.y == new_loc.y) {
                        move_blocked = true;
                        if(is_enemy(e, other)) {
                            spdlog::info("Entity {} attacking entitiy {}", e.id(), other.id());
                            const int damage = dice::roll(m_abilities.getAbility("Attack")->damage);
                            other.set<combat_intent>({ e, m_abilities.getAbility("Attack"), { damage } });
                        }
                    }
                }
            }

            if(!move_blocked) {
                // Do NOT change cur_loc here; defer committing until interpolation completes.
                // Capture starting point for the first queued move.
                // Avoid enqueueing duplicate consecutive targets.
                if(loc.move_queue.empty() || loc.move_queue.back() != new_loc) {
                    // spdlog::debug("Entity {} queued move to location ({}, {})", e.id(), new_loc.x, new_loc.y);
                    loc.move_queue.emplace_back(new_loc);
                }
            }

            // If player controlled unit, add the action intent, then AI can act and we can update UI.
            if(e.has<player_controlled>()) {
                // spdlog::debug("Add action intent to player controlled entity {}", e.id());
                e.add<action_intent>();
            }
        }
        e.remove<direction_intent>();
    });
    
    // System to update hurt animation timers
    m_world.system<hurt_animation>("HurtAnimationSystem").kind(flecs::OnUpdate).each([this](flecs::entity e, hurt_animation& hurt) {
        hurt.timer += this->m_world.delta_time();
        if(hurt.timer >= hurt.duration) {
            e.remove<hurt_animation>();
            
            if(e.has<renderable>()) {
                e.get_mut<renderable>().sprite->setAnimation("idle-east");
            }
        }
    });
    
    m_world.system<location, renderable>("RenderPositionUpdateSystem").kind(flecs::OnUpdate).each([this](flecs::entity e, location& loc, renderable& rend) {
        // Handle movement interpolation
        if(loc.is_moving) {
            // Accumulate movement progress based on movement speed and delta time
            loc.progress += loc.movement_speed * this->m_world.delta_time();
            
            if(loc.progress >= 1.0f) {
                // Reached destination
                loc.cur_loc = loc.move_queue.front();
                loc.position = mapToScreenCoords(loc.cur_loc);
                loc.move_queue.pop_front();
                loc.is_moving = false;
                loc.progress = 0.0f;
                
                // If player and no more moves queued, switch to idle
                if(e.has<player_controlled>() && loc.move_queue.empty() && rend.sprite) {
                    rend.sprite->setAnimation("idle-east");
                }
            } else {
                // Interpolate between start (pre_loc) and end (move_queue.front())
                const auto& target = loc.move_queue.front();
                const glm::vec3 start_pos = mapToScreenCoords(loc.pre_loc);
                const glm::vec3 end_pos = mapToScreenCoords(target);
                const float t = glm::clamp(loc.progress, 0.0f, 1.0f);
                loc.position = glm::mix(start_pos, end_pos, t);
            }
        }

        // Start a new move if queue has entries and not currently moving
        if(!loc.move_queue.empty() && !loc.is_moving) {
            loc.pre_loc = loc.cur_loc;
            loc.is_moving = true;
            loc.progress = 0.0f;
            
            // If player entity, switch to walk animation
            if(e.has<player_controlled>() && rend.sprite) {
                rend.sprite->setAnimation("walk-east");
            }
        }

        // Update sprite instance if still valid
        if(rend.sprite) {
            // For non-player entities, check visibility before rendering
            const bool is_player = e.has<player_controlled>();
            const float visibility = !is_player ? this->m_map1->visibility(loc.cur_loc.x, loc.cur_loc.y) : 1.0f;
            if(visibility < 0.3f && !is_player) {
                // Entity is on a non-visible tile, don't render
                return;
            }
            
            // Check if this entity is in a highlighted tile
            const float vcolor = static_cast<uint8_t>(255 * visibility);
            glm::u8vec4 color(vcolor, vcolor, vcolor, 255);
            
            // Apply hurt animation flash (higher priority than targeting)
            if(e.has<hurt_animation>()) {
                const auto& hurt = e.get<hurt_animation>();
                // Quick flash that fades over duration - use sine for smooth pulsing
                float t = glm::clamp(hurt.timer / hurt.duration, 0.0f, 1.0f);
                float intensity = std::sin((1.0f - t) * 3.14159f); // 1->0 over duration

                // Tint red by reducing G/B channels based on intensity
                uint8_t gb = static_cast<uint8_t>(255.0f * (1.0f - 0.85f * intensity));
                color = glm::u8vec4(255, gb, gb, 255);
            }
            else if(this->m_need_mouse_target && this->m_highlighted_tiles.find(loc.cur_loc) != this->m_highlighted_tiles.end()) {
                // Apply flashing red tint using sine wave (period ~0.5 seconds)
                float flash = (std::sin(this->m_target_flash_time * 12.0f) + 1.0f) * 0.5f; // 0.0 to 1.0
                uint8_t red = 255;
                uint8_t other = static_cast<uint8_t>(255 * (1.0f - flash * 0.7f)); // Darken green/blue by up to 70%
                color = glm::u8vec4(red, other, other, 255);
            }
            
            rend.sprite->updateInstance(loc.position, color);
        }
    });
    // XXX simple AI system for testing.
    // Should move to a more complex behavior tree or similar later.
    // using the iterator to allow better access to everything.
    // m_world.system<const ai_controlled, location, const perceptive>("AIControl").kind(flecs::OnUpdate).each(
    //     [this](flecs::entity e, const ai_controlled&, location& loc, const perceptive& percept) {
    //         // Simple AI: move towards player if within sight range.
    //         const auto& player_loc = this->m_player.get<location>().cur_loc;
    //         int dx = player_loc.x - loc.cur_loc.x;
    //         int dy = player_loc.y - loc.cur_loc.y;
    //         int distance = std::abs(dx) + std::abs(dy);
    //         if(distance <= percept.sight_radius) {
    //             // Move towards player.
    //             int step_x = (dx != 0) ? (dx / std::abs(dx)) : 0;
    //             int step_y = (dy != 0) ? (dy / std::abs(dy)) : 0;
    //             e.set<direction_intent>({ step_x, step_y });
    //         }
    //     }
    // );

    m_world.system<const perceptive>("ActionSystem").with<action_intent>().with<ai_controlled>().kind(flecs::OnUpdate).each(
        [this](flecs::entity e, const perceptive& percept) { 
            // Simple AI: move towards player if within sight range.
            // spdlog::debug("ActionSystem -- AI entity {} taking action.", e.id());
            const auto& loc = e.get<location>();
            const auto& player_loc = this->m_player.get<location>().cur_loc;
            int dx = player_loc.x - loc.cur_loc.x;
            int dy = player_loc.y - loc.cur_loc.y;
            int distance = std::abs(dx) + std::abs(dy);
            if(distance <= percept.sight_radius) {
                // Move towards player, prefer cardinal directions (no diagonal)
                // Choose the axis with greater distance
                int step_x = 0;
                int step_y = 0;
                if(std::abs(dx) > std::abs(dy)) {
                    step_x = (dx != 0) ? (dx / std::abs(dx)) : 0;
                } else if(dy != 0) {
                    step_y = (dy / std::abs(dy));
                }
                e.set<direction_intent>({ step_x, step_y });
            }
            e.remove<action_intent>();
        }
    );

    m_world.system<>("PlayerTookAction").with<action_intent>().with<player_controlled>().kind(flecs::OnUpdate).each([this](flecs::entity e) {
        // spdlog::info("PlayerTookAction -- Player took an action, letting AI act.");
        for(auto& e : this->m_entities) {
            if(e.has<ai_controlled>()) {
                e.add<action_intent>();
            }
        }
        ++this->m_turn_count;
        this->m_ui_update = true;
        this->m_map_updated = true;
        e.remove<action_intent>();
    });
    // Update the UI.
    m_world.system("UpdateUI").kind(flecs::PostUpdate).run([this](flecs::iter&) {
        if(this->m_ui_update && this->m_player.is_alive()) {
            // Explicitly copy components before posting to ensure std::any stores value, not reference
            stats player_stats = this->m_player.get<stats>();
            harmable player_harmable = this->m_player.get<harmable>();
            mana player_mana = this->m_player.get<mana>();
            stamina player_stamina = this->m_player.get<stamina>();
            core::application::get().postMessage({ "ui_layer", player_stats });
            core::application::get().postMessage({ "ui_layer", player_harmable });
            core::application::get().postMessage({ "ui_layer", player_mana });
            core::application::get().postMessage({ "ui_layer", player_stamina });
        }
        this->m_ui_update = false;
    });

    auto& app = core::application::get();
    auto& graphics = app.getGraphics();
    auto size{ app.getFramebufferSize() };

    // Setup content rect and clipping scope for map rendering.
    setContentRect(glm::vec4(0, 0, size.x * 0.8f, size.y * 0.8f));
    m_map_clip_scope = graphics.createClipScope(getContentRect());

    // Create a camera which constitues the entire content area.
    // This applies a top-left origin for 2D rendering.
    m_camera = tr::CameraCreateOrtho(
        getContentRect().x, 
        getContentRect().y, 
        getContentRect().x + getContentRect().z, 
        getContentRect().y + getContentRect().w, 
        -1.0f, 1.0f
    );
    m_view = calcViewMatrix();
    
    // glm::vec3 player_screen_pos{ 0.0f };
    // mapToScreenCoords(m_player.get<location>(), player_screen_pos);
    // m_player.get<renderable>().sprite->updateInstance(player_screen_pos, glm::u8vec4(255));

    // m_sdf_shader = graphics.getShader("sdf_text");
    // glm::mat4 camera = tr::CameraCreateOrtho(-size.x / 2.f, size.x / 2.f, size.y / 2.0f, -size.y / 2.0f, -2.0f, 2.0f);
    // m_sdf_shader->apply();
    // m_sdf_shader->setUniform("projection", camera, sizeof(glm::mat4));
    
    // m_mr_model_id = m_sdf_shader->getUniformId("model");

    // m_square_font = tr::font::load(graphics, "fonts/square.png", "fonts/square.json");

    // m_map_sb = std::make_unique<tr::sprite_batcher_2d>(graphics, m_square_font.texture());
    // m_sb_entities = std::make_unique<tr::sprite_batcher_2d>(graphics, m_square_font.texture());

    // m_mr = std::make_unique<map_render>(m_map1, m_square_font);
    // m_map_sb->reserve(m_map1.getWidth() * m_map1.getHeight());
    // m_mr->updateMap(m_map1);

    // Calculate initial map view matrix, centered on player.
    // Force an update of the map model matrix.
    // m_map_model = CalcMapViewMatrix(
    //     m_player, 
    //     (m_content_rect.z - size.x) / 2.0f, 
    //     (m_content_rect.w - size.y) / 2.0f, 
    //     m_square_font.pixel_scale() * m_font_pixel_size
    // );
    // m_map_model_changed = true;

    // tr::color_target_description no_alpha_blend_desc {
    //     .m_blend_enabled = true,
    //     .m_src_color_blend_factor = tr::blend_factor::src_alpha,
    //     .m_dst_color_blend_factor = tr::blend_factor::zero,
    //     .m_src_alpha_blend_factor = tr::blend_factor::one_minus_src_alpha,
    //     .m_dst_alpha_blend_factor = tr::blend_factor::one,
    //     .m_color_blend_op = tr::blend_op::add,
    //     .m_alpha_blend_op = tr::blend_op::add,
    // };
    // m_no_alpha_blend_ct = graphics.createColorTarget(no_alpha_blend_desc);

}

void game_layer::onResize(int width, int height)
{
    // Resize the clipping scope for the map rendering.
    m_map_clip_scope->onChange(0.f, 0.f, width * 0.8f, height * 0.8f);
    m_content_rect = glm::vec4(0.f, 0.f, width * 0.8f, height * 0.8f);

    // Recreate the camera for the new content rect size.
    m_camera = tr::CameraCreateOrtho(
        getContentRect().x, 
        getContentRect().y, 
        getContentRect().x + getContentRect().z, 
        getContentRect().y + getContentRect().w, 
        -1.0f, 1.0f
    );
    m_view = calcViewMatrix();

    // Recalculate the orthographic projection matrix for the SDF shader.
    // glm::mat4 camera = tr::CameraCreateOrtho(-width / 2.f, width / 2.f, height / 2.0f, -height / 2.0f, -2.0f, 2.0f);
    // m_sdf_shader->apply();
    // m_sdf_shader->setUniform("projection", camera, sizeof(glm::mat4));

    // Mark the map as needing to be redrawn.
    // m_map_updated = true;
}

void game_layer::cancelTargeting()
{
    m_need_mouse_target = false;
    m_selected_ability = nullptr;
    SDL_SetCursor(SDL_GetDefaultCursor());
    m_target_flash_time = 0.0f;

    // Clear the color information. 
    m_map1->clearRenderInfo();
    m_map_recolor = true;
    m_highlighted_tiles.clear();

    // Destroy all targeting marker instances
    for(auto& kv : m_target_markers) {
        if(kv.second) {
            m_animated_sprite_renderer.destroyInstance(kv.second);
        }
    }
    m_target_markers.clear();
}

bool game_layer::handleRangedTargeting(int mx, int my)
{
    rl::map_location map_loc;
    if(screenToMapCoords(mx, my, map_loc)) {
        // XXX clear highlight from previous target locations, if there not currently highlighted.
        std::set<rl::map_location> was_highlighted;
        was_highlighted.swap(m_highlighted_tiles);

        const int dx = map_loc.x - m_player.get<location>().cur_loc.x;
        const int dy = map_loc.y - m_player.get<location>().cur_loc.y;

        if(m_map1->isWalkable(map_loc) && (dx * dx + dy * dy) < m_selected_ability->range * m_selected_ability->range) {
        // Calculate potential targets for the spell range.
            for(int y = -m_selected_ability->area_of_effect; y <= m_selected_ability->area_of_effect; ++y) {
                for(int x = -m_selected_ability->area_of_effect; x <= m_selected_ability->area_of_effect; ++x) {
                    const rl::map_location loc{ map_loc.x + x, map_loc.y + y };
                    // n.b. loc needs to be visible from the point of view of map_loc.
                    if((x * x + y * y) <= (m_selected_ability->area_of_effect * m_selected_ability->area_of_effect)
                        && m_map1->isWalkable(loc)
                        && m_map1->visibleFrom(map_loc, loc)) {

                        m_highlighted_tiles.insert(loc);

                        // Animated targeting marker: create/update instance at this tile
                        if(m_target_markers.find(loc) == m_target_markers.end()) {
                            auto* inst = m_animated_sprite_renderer.createSpriteInstance("target_marker");
                            if(inst) {
                                inst->setAnimation("pulse");
                                auto screen_pos = mapToScreenCoords(loc);
                                inst->updateInstance(glm::vec2(screen_pos), glm::u8vec4(255));
                                m_target_markers.emplace(loc, inst);
                            }
                        } else {
                            auto* inst = m_target_markers[loc];
                            if(inst) {
                                inst->updateInstance(glm::vec2(mapToScreenCoords(loc)), glm::u8vec4(255));
                            }
                        }
                    }
                }
            }
        }

        // Remove markers for tiles no longer highlighted
        for(auto& loc : was_highlighted) {
            if(m_highlighted_tiles.find(loc) == m_highlighted_tiles.end()) {
                // Destroy any existing marker instance for this tile
                auto it = m_target_markers.find(loc);
                if(it != m_target_markers.end()) {
                    if(it->second) {
                        m_animated_sprite_renderer.destroyInstance(it->second);
                    }
                    m_target_markers.erase(it);
                }
            }
        }

        // Only need to update if the mouse has moved.
        return true;
    }
    return false;
}

/// Calculate the map offset based on the player's position and the content rect size.
void game_layer::calculateMapOffset()
{
    // XXX I think we can replace this code by just storing the viewModel screen position into m_map_offset.
    const auto& player_loc = m_player.get<location>().cur_loc;

    auto tiles_x2 = static_cast<int>((m_content_rect.z - m_content_rect.x) / static_cast<int>(m_mr->getTileWidth())) / 2;
    auto tiles_y2 = static_cast<int>((m_content_rect.w - m_content_rect.y) / static_cast<int>(m_mr->getTileHeight())) / 2;

    m_map_offset.x = player_loc.x - tiles_x2;
    m_map_offset.y = player_loc.y - tiles_y2;

    // Clamp the map offset to the bounds of the map.
    m_map_offset.x = std::clamp(static_cast<int>(m_map_offset.x), 0, static_cast<int>(m_map1->getWidth()) - 1);
    m_map_offset.y = std::clamp(static_cast<int>(m_map_offset.y), 0, static_cast<int>(m_map1->getHeight()) - 1);
    // spdlog::debug("Map offset: {}, {}; Player: {}, {}", m_map_offset.x, m_map_offset.y, player_loc.x, player_loc.y);
}

/// Handle input events, update player position and recalculate map view matrix if needed.
/// @param evt The event to handle, must be an SDL_Event of type SDL_EVENT_KEY
bool game_layer::onEvent(const core::event& evt, bool swallowed)
{
    const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());

    if(swallowed || e == nullptr) {
        return false;
    }

    // bool update_map{ false };

    if(e->type == SDL_EVENT_KEY_DOWN) {
        if(!m_player.is_alive()) {
            // Dead players can't do anything.
            return false;
        }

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
        } else if(e->key.scancode == SDL_SCANCODE_1) {

            // XXX Need to do a lookup here of what ability is bound to '1'.
            auto ab = m_abilities.getAbility("Fireball");

            // We want to know earlier if we can cast the spell or not.
            if(!CheckAbilityCost(m_player, ab)) {
                core::application::get().postMessage({
                    "ui_layer", 
                    "Not enough mana to cast spell."
                });
                spdlog::info("Not enough mana to cast spell (need {}, have {})", ab->base_cost, m_player.get<mana>().cur_mana);
                return false;
            }

            if(ab->range > 1) {
                // While in targeting mode, movement keys should move the target cursor.
                // Mouse clicks should select the target location/entity.
                // Escape should exit targeting mode.
                // While in targeting mode, we should draw the target cursor on the map.
                // targeting mode should also probably draw a line from the player to the target cursor, if the spell is location based.
                // If the spell is entity based, we should highlight the target entity.
                // We need to select a target location for the spell, or a target entity.
                m_need_mouse_target = true;
                SDL_SetCursor(SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR));
            }

            m_selected_ability = ab;
            spdlog::debug("Casting spell {}", m_selected_ability->name);
            
            if(m_need_mouse_target) {
                float mx, my;
                core::application::get().getMouseState(mx, my);
                if(handleRangedTargeting(mx, my)) {
                    m_map_recolor = true;
                    return true;
                }
            }
        } else if(e->key.scancode == SDL_SCANCODE_2) {
            // Use ability bound to '2'.
            spdlog::debug("Using ability 2");
            // auto& sprite = m_animated_sprite_renderer.getSprite(0);
            // static int x{ 0 };
            // static int y{ 0 };
            // x += sprite.getAdvance().x;
            // if(x > 256) {
            //     x = 0;
            // }
            // sprite.setPosition(glm::vec2(x, y));

        } else if(e->key.scancode == SDL_SCANCODE_PERIOD || e->key.scancode == SDL_SCANCODE_KP_PERIOD) {
            // End turn.
            spdlog::debug("Player ends turn.");

            core::application::get().postMessage({
                "ui_layer", 
                fmt::format("{} waits this turn.", std::string_view{ m_player.get<stats>().name })
            });

            m_player.add<action_intent>();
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

        // Setting the direction intent will cause the movement system to process the movement.
        m_player.set<direction_intent>({ x, y });

    } else if(e->type == SDL_EVENT_MOUSE_WHEEL) {
        const bool in_content_area 
            = e->wheel.mouse_x >= m_content_rect.x && e->wheel.mouse_x <= m_content_rect.z
            && e->wheel.mouse_y >= m_content_rect.y && e->wheel.mouse_y <= m_content_rect.w;
        
        if(in_content_area) {
            // Only handle input if the mouse is in the map content area.
            // if(e->wheel.y > 0) {
            //     m_font_pixel_size *= 1.05f;
            // } else if(e->wheel.y < 0) {
            //     m_font_pixel_size /= 1.05f;
            // }
            // update_map = true;
            // m_map_updated = true;
        }
    } else if(e->type == SDL_EVENT_MOUSE_MOTION) {

        //m_animated_sprite_renderer.getSprite(0).setPosition(glm::vec2(e->motion.x, e->motion.y));

        if(m_need_mouse_target) {

            if(handleRangedTargeting(e->motion.x, e->motion.y)) {
                // update_map = true;
            }

        }
    } else if(e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {

        rl::map_location mloc;
        if(screenToMapCoords(e->button.x, e->button.y, mloc)) {
            spdlog::debug("Mouse button down at screen: {:02f}x{:02f}; map: {}x{}", e->button.x, e->button.y, mloc.x, mloc.y);
            spdlog::debug("Player at {}x{}", m_player.get<location>().cur_loc.x, m_player.get<location>().cur_loc.y);
        }

        if(m_need_mouse_target && (e->button.button == SDL_BUTTON_LEFT || e->button.button == SDL_BUTTON_RIGHT)) {

            rl::map_location target_loc;
            if(screenToMapCoords(e->button.x, e->button.y, target_loc)) {
                if(!m_map1->isWalkable(target_loc) 
                    || !m_map1->isWithinRange(target_loc, target_loc, m_selected_ability->area_of_effect)
                    || !m_map1->isVisible(target_loc)
                ) {
                    spdlog::info("Can't cast spell at {}, {} (not walkable)", target_loc.x, target_loc.y);
                    return false;
                }

                if(PayAbilityCost(m_player, m_selected_ability) == false) {
                    spdlog::info("Can't pay cost for spell {}", m_selected_ability->name);
                    core::application::get().postMessage({
                        "ui_layer", 
                        fmt::format("Not enough resources to {} {}.", 
                            m_selected_ability->cst_type == rl::cost_type::mana ? "cast" : "use",
                            m_selected_ability->name)
                    });
                    cancelTargeting();
                    return false;
                }

                spdlog::debug("Execute cast on location {}x{}", target_loc.x, target_loc.y);

                // Setup particle system for spell effect here.
                // m_particle_systems.emplace_back(CreateSpellParticleSystem(
                //     m_square_font.pixel_scale() * m_font_pixel_size,
                //     m_selected_ability,
                //     target_loc,
                //     m_player.get<location>().cur_loc
                // ));
    auto m_particle_system = std::make_unique<tr::particles::particle_system>(core::application::get().getGraphics());
    auto emitter = std::make_unique<tr::particles::emitter>(m_particle_system.get());
    emitter->setEmitterShape(tr::particles::emitter::emitter_shape::sphere)
        .setEmissionRate(10.0f) // particles per second
        .setEmitterSpread(0.0f)
        .setEmitterRadius(0.5f)
        .setEmitterPosition(glm::vec3(0.0f, 0.0f, 0.0f))
        .setEmitterDimensions(glm::vec3(1.0f, 1.0f, 1.0f))
        .setEmitterLifeTime(0.0f);
    
    emitter->setParticleInitialSpeed(0.5f)
        .setParticleInitialSpeed(1.0f)
        .setParticleSize(glm::vec2(0.05f, 0.05f)/* * m_square_font.pixel_scale() * m_font_pixel_size*/)
        .setParticleLifeTime(2.0f)
        .setParticleDirection(glm::vec3(1.0f, 0.0f, 0.0f))
        .setParticleNormal(glm::vec3(0.0f, 1.0f, 0.0f))
        .setParticleRadius(1.0f)
        .setParticlePathType(tr::particles::particle_path_type::PARTICLE_PATH_DEFAULT);

    m_particle_system->setLifeTime(0.0f); // infinite lifetime
    m_particle_system->addEmitter(std::move(emitter));
    m_particle_system->addColorStop(glm::vec4(1.0f, 0.5f, 0.0f, 1.0f), 0.0f); // orange at start
    m_particle_system->addColorStop(glm::vec4(1.0f, 1.0f, 0.0f, 0.5f), 0.5f); // yellow at mid-life
    m_particle_system->addColorStop(glm::vec4(1.0f, 1.0f, 1.0f, 0.0f), 1.0f); // transparent white at end
    m_particle_systems.emplace_back(std::move(m_particle_system));

                const int damage = dice::roll(m_selected_ability->damage);

                // XXX we should check for a target entity at this location and target that instead.
                // For now we just damage any enemy at this location.
                for(auto& entity : m_entities) {
                    if(entity.is_alive()) {
                        auto& e_loc = entity.get<location>().cur_loc;
                        if(m_map1->isWithinRange(target_loc, e_loc, m_selected_ability->area_of_effect)) {
                            entity.set<combat_intent>({ m_player, m_selected_ability, {  damage } });
                        }
                    }
                }

                cancelTargeting();

                // for(auto& e : m_entities) {
                //     e.add<action_intent>();
                // }
            }
        }
    }

    // if(update_map) {
    //     //m_map_updated = true;
    //     auto size{ core::application::get().getFramebufferSize() };
    //     m_map_model = CalcMapViewMatrix(
    //         m_player, 
    //         (m_content_rect.z - size.x) / 2.0f, 
    //         (m_content_rect.w - size.y) / 2.0f, 
    //         m_square_font.pixel_scale() * m_font_pixel_size
    //     );
    //     m_map_model_changed = true;
    //     m_map_recolor = true;
    // }

    // return update_map;
    return true;
}

void game_layer::onUpdate(double delta)
{
    core::app_message msg;
    if(core::application::get().pollMessage("game_layer", msg)) {
        spdlog::debug("unprocessed message for game_layer");
    }

    // Process any signals generated.
    m_signal_queue.process();

    // Advance ECS first so movement/state are updated for this frame
    const bool progress = m_world.progress(static_cast<ecs_ftime_t>(delta));
    if(!progress) {
        log_throw("ECS progress failed, exiting.");
    }

    m_view = calcViewMatrix();
    m_mr->setView(m_view);

    // Recompute visibility based on player position when flagged
    // XXX should be part of a system that runs when the map_location component changes.
    // XXX should also consider light sources and infravision etc.
    if(m_map_updated) {
        // Recompute view each frame after movement so camera and actors stay in sync

        // Update map renderer matrices every frame
        m_mr->setProjection(m_camera);

        // spdlog::debug("sr: {}, max_sr: {}", m_player.get<perceptive>().sight_radius, m_player.get<perceptive>().max_sight_radius);
        m_map1->computeVisibility(
            m_player.get<location>().cur_loc.x, 
            m_player.get<location>().cur_loc.y, 
            m_player.get<perceptive>().sight_radius,
            m_player.get<perceptive>().max_sight_radius
        );

        m_map_updated = false;
    }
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

    // Remove unalive enemies
    m_entities.erase(std::remove_if(m_entities.begin(), m_entities.end(), [](const auto& enemy) {
        return !enemy.is_alive();
    }), m_entities.end());

    // Game Over if the player is dead.
    if(!m_player.is_alive()) {
        static bool dead_message{ false };
        if(!dead_message) {
            spdlog::info("You are dead! Game Over.");
            dead_message = true;
        }
        // XXX should probably signal the application to exit or go to a game over screen.
        // core::application::get().deathScreen();
    }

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

    for(auto& ps : m_particle_systems) {
        // XXX don't need to set these every frame, only when they change.
        // ps->setView(m_map_model);
        // glm::vec3 eye    = glm::vec3(0.0f, 2.0f, 0.0f);
        // glm::vec3 center = glm::vec3(0.0f, 0.0f, 0.0f);
        // glm::vec3 up     = glm::vec3(0.0f, 0.0f, -1.0f);
        // ps->setView(glm::lookAt(eye, center, up));
        // auto size{ core::application::get().getFramebufferSize() };
        // ps->setProjection(tr::CameraCreateOrtho(-size.x / 2.f, size.x / 2.f, size.y / 2.0f, -size.y / 2.0f, -2.0f, 2.0f));
        //ps->setProjection(tr::CameraCreateOrtho(-2.0f, 2.0f, -2.0f, 2.0f, -10.0f, 10.0f));
        ps->setProjection(m_camera);
        ps->setView(m_view);
        ps->onUpdate(static_cast<float>(delta));
    }

    // Remove finished particle systems.
    m_particle_systems.erase(std::remove_if(m_particle_systems.begin(), m_particle_systems.end(), 
        [](const auto& ps) {
            return ps->isFinished();
    }), m_particle_systems.end());

}

void game_layer::onRender()
{
    auto& gfx = core::application::get().getGraphics();

    tr::scope_guard cs{ m_map_clip_scope };

    gfx.setViewport(m_content_rect);

    gfx.enableAlphaBlending(true);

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

    // for(auto& ps : m_particle_systems) {
    //     ps->onRender();
    // }
}
