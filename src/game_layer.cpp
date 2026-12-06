#include <SDL3/SDL_events.h>
#include <spdlog/spdlog.h>

#include <glm/gtc/type_ptr.hpp>

#include <core_util.h>
#include <tr/resource.h>

#include "rl/rl_map.h"

#include "application.h"
#include "tr/tr_camera.h"
#include "game_layer.h"
#include "hud_snapshot.h"
#include "wren_prefabs.h"
#include "viewport_layout.h"
#include "rng.h"
#include "dice.h"

#include "components/harmable.h"
#include "components/inventory.h"
#include "components/mana.h"
#include "components/stamina.h"
#include "components/stats.h"

/// Player tag component.
struct player_controlled{ };

/// AI controlled tag component.
struct ai_controlled{ };

using rl::action_intent;
using rl::allegiance;
using rl::location;
using rl::over_time_effect;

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

void game_layer::applyHealthChange(flecs::entity entity, harmable& target, int amount, const std::string& message)
{
    if (target.cur_hp <= 0)
        return;
    if (amount > 0 && target.invulnerable)
        return;

    target.cur_hp = std::min(target.max_hp, target.cur_hp - amount);
    if (!message.empty())
        core::application::get().postMessage({ "ui_layer", message });
    m_ui_update = true;
    if (target.cur_hp > 0)
        return;

    const std::string_view entityName = entity.has<stats>() ? std::string_view(entity.get<stats>().name) : std::string_view("Entity");
    core::application::get().postMessage({ "ui_layer", fmt::format("{} is killed.", entityName) });
    if (auto* render = entity.try_get_mut<renderable>(); render && render->sprite) {
        m_animated_sprite_renderer.destroyInstance(render->sprite);
        render->sprite = nullptr;
    }
    entity.destruct();
}

void game_layer::updatePlayerVisibility()
{
    const auto& tile = m_player.get<location>().cur_loc;
    const auto& sight = m_player.get<perceptive>();
    const int lightRadius = rl::equipmentLightRadius(m_player.get<inventory>());
    m_map1->computeVisibility(tile.x, tile.y, std::max(sight.sight_radius, lightRadius),
        std::max(sight.max_sight_radius, lightRadius));
    if (m_mr)
        m_mr->markDirty();
}

void game_layer::combatSystem3(flecs::entity e, harmable& target_health, combat_intent& intent)
{
    for (const auto& attack : intent.attacks) {
        if (!e.is_alive() || target_health.cur_hp <= 0)
            break;
        if (!attack.attacker.is_alive() || !attack.ability)
            continue;

        std::string attack_type_str;
        switch (attack.ability->dmg_type) {
        case rl::damage_type::none:
            spdlog::warn("Ability '{}' has no damage type; skipping attack.", attack.ability->name);
            continue;
        case rl::damage_type::physical:
            attack_type_str = "hits";
            break;
        case rl::damage_type::arcane:
        case rl::damage_type::fire:
        case rl::damage_type::ice:
        case rl::damage_type::lightning:
            attack_type_str = fmt::format("casts {}", attack.ability->name);
            break;
        case rl::damage_type::poison:
            attack_type_str = "poisons";
            break;
        case rl::damage_type::healing:
            attack_type_str = "heals";
            break;
        case rl::damage_type::slashing:
            attack_type_str = "slashes";
            break;
        case rl::damage_type::piercing:
            attack_type_str = "pierces";
            break;
        case rl::damage_type::blunt:
            attack_type_str = "bludgeons";
            break;
        }

        const bool isHealing = (attack.ability->dmg_type == rl::damage_type::healing);
        const int amount = isHealing ? -attack.result.damage : attack.result.damage;

        if (amount > 0 && !target_health.invulnerable) {
            if (!e.has<hurt_animation>()) {
                e.add<hurt_animation>();
                if (auto* rend = e.try_get_mut<renderable>(); rend && rend->sprite)
                    rend->sprite->setAnimation("hurt");
            } else {
                e.get_mut<hurt_animation>().timer = 0.0f;
            }
        }

        const std::string_view attackerName = attack.attacker.has<stats>() ? std::string_view(attack.attacker.get<stats>().name) : std::string_view("Attacker");
        const std::string_view targetName = e.has<stats>() ? std::string_view(e.get<stats>().name) : std::string_view("Target");
        const std::string damage_msg = fmt::format("{} {} on {} for {} {}.",
            attackerName, attack_type_str, targetName, attack.result.damage, isHealing ? "healing" : "damage");

        applyHealthChange(e, target_health, amount, damage_msg);
    }

    if (e.is_alive())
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

    // Grab a random name for the player. XXX In practice we should get this from a character creation screen.
    std::string player_name{ "Nameless Hero" };
    if (game_data.contains("names")
        && game_data["names"].contains("male")
        && game_data["names"]["male"].contains("fixed")
        && game_data["names"]["male"]["fixed"].is_array()
        && !game_data["names"]["male"]["fixed"].empty()) {
        auto& male_names = game_data["names"]["male"]["fixed"];
        const size_t index = static_cast<size_t>(rng::randomize(0, static_cast<int64_t>(male_names.size() - 1)));
        player_name = male_names[index].get<std::string>();
    }

    // All players start with a torch equipped.
    // XXX we should get a default inventory list from config.
    auto torch = m_items.getItem("Torch");
    torch.equipped = true;

    auto player_spawn = m_map1->getSpawnPoints().front();
    auto player_spawn_screen = mapToScreenCoords(player_spawn);
    m_entities.emplace_back(m_world.entity("Player")
        .set<location>({ player_spawn, {} })
        .set<movement_animation>({ player_spawn_screen, player_spawn })
        .set<harmable>({ 50, 50 })
        .set<mana>({ 100, 100 })
        .set<stamina>({ 100, 100 })
        .set<inventory>({ { torch } })
        .add<player_controlled>()
        .set<stats>({ player_name, 18.0f, 10, 10, 10, 10, 10, 10, 0, 5.0f, "Human" })
        .set<perceptive>({ 2, 5, 3 })
        .set<renderable>({ player_sprite_instance })
    );
    m_player = m_entities.back();
    spdlog::debug("Spawning player at tile position {}x{}, screen space: ({}, {}, {})", player_spawn.x, player_spawn.y, player_spawn_screen.x, player_spawn_screen.y, player_spawn_screen.z);

    updatePlayerVisibility();

    if(!m_game_data.contains("mobs")) {
        log_throw("No mobs defined in game data!");
    }
    // Iterate over all defined mobs and create prefab entities.
    for(const auto& [name, data] : m_game_data["mobs"].items()) {
        if(!data.contains("tags")) {
            log_throw("Mob {} has no tags defined!", name);
        }

        const auto& tags = data.at("tags");
        const auto attributes = tags.value("stats", nlohmann::json::object());
        const auto senses = tags.value("perceptive", nlohmann::json::object());
        const int health_value = GetDiceValue(tags.value("harmable", nlohmann::json(1)));
        const int stam_value = GetDiceValue(tags.value("stamina", nlohmann::json(0)));
        const int mana_value = GetDiceValue(tags.value("mana", nlohmann::json(0)));

        // XXX process iventory items here.

        std::vector<rl::item> items;
        if(tags.contains("inventory")) {
            for(const auto& item_entry : tags["inventory"]) {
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
                attributes.value("strength", 10),
                attributes.value("dexterity", 10),
                attributes.value("constitution", 10),
                attributes.value("intelligence", 10),
                attributes.value("wisdom", 10),
                attributes.value("charisma", 10),
                attributes.value("experience", 0),
                attributes.value("movement_speed", 1.0f),
                attributes.value("race", std::string{}),
            })
            .set<perceptive>({
                senses.value("sight_range", 3),
                senses.value("max_sight_radius", 5),
                senses.value("hearing_range", 3),
            })
        ;
        mob_entity.set_name(name.c_str());

        // Set allegiance based on tags. N.B. hostile is the default for anything not specified.
        allegiance groups;
        if(tags.contains("friendly")) {
            if(!tags["friendly"].is_array()) {
                log_throw("Mob {} friendly tag is not an array!", name);
            }
            for(auto& item : tags["friendly"].items()) {
                groups.reactions.emplace(std::make_pair(item.value(), allegiance::reaction::friendly));
            }
        }
        if(tags.contains("neutral")) {
            if(!tags["neutral"].is_array()) {
                log_throw("Mob {} neutral tag is not an array!", name);
            }
            for(auto& item : tags["neutral"].items()) {
                groups.reactions.emplace(std::make_pair(item.value(), allegiance::reaction::neutral));
            }
        }
        if(tags.contains("hostile")) {
            if(!tags["hostile"].is_array()) {
                log_throw("Mob {} hostile tag is not an array!", name);
            }
            for(auto& item : tags["hostile"].items()) {
                groups.reactions.emplace(std::make_pair(item.value(), allegiance::reaction::hostile));
            }
        }
        if(!groups.reactions.empty()) {
            mob_entity.set<allegiance>(groups);
        }

        if(tags.contains("lootable")) {
            const auto& lootable_type = tags["lootable"]["type"];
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

            const uint32_t experience = GetDiceValue(tags["lootable"]["experience"]);

            mob_entity.set<lootable>({ static_cast<uint64_t>(GetDiceValue(tags["lootable"]["quantity"])) * multiplier, experience });
        }

        if (!data.contains("render"))
            log_throw("Mob {} has no render data!", name);
        m_animated_sprite_renderer.createSprite(name, data["render"]);
        m_prefabs.emplace(name, mob_entity);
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
    constexpr size_t maxSpawnAttempts = 256;
    for (size_t n = 0; n < enemy_count; ++n) {
        rl::map_location new_spawn_point;
        bool foundSpawn = false;
        for (size_t attempt = 0; attempt < maxSpawnAttempts; ++attempt) {
            new_spawn_point = m_map1->getMobSpawnPoint();
            bool conflict = (new_spawn_point == m_player.get<location>().cur_loc);
            if (!conflict) {
                for (const auto& e : m_entities) {
                    if (new_spawn_point == e.get<location>().cur_loc) {
                        conflict = true;
                        break;
                    }
                }
            }
            if (!conflict) {
                foundSpawn = true;
                break;
            }
        }
        if (!foundSpawn) {
            spdlog::warn("Stopped mob spawning after {} enemies: no unoccupied floor tile found.", n);
            break;
        }

        auto sprite_ref = m_animated_sprite_renderer.createSpriteInstance("Goblin Warrior");
        sprite_ref->setAnimation("idle-east");
        m_entities.emplace_back(createEntityFromPrefab("Goblin Warrior")
            .set<location>({ new_spawn_point, {} })
            .set<movement_animation>({ mapToScreenCoords(new_spawn_point), new_spawn_point })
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

    // Setup systems in turn-resolution order:
    // 1. Resolve player combat/over-time effects first (so fatally struck mobs don't counterattack).
    // 2. Wake surviving AI actors when the player took an action.
    // 3. AI chooses direction, then MovementSystem executes moves/queues AI attacks.
    m_world.system<harmable, combat_intent>("CombatSystem").kind(flecs::OnUpdate).each([this](flecs::entity e, harmable& harm, combat_intent& intent) {
        this->combatSystem3(e, harm, intent);
        this->m_ui_update = true;
    });
    m_world.system<over_time_effect, harmable>("ApplyOverTimeEffect").with<action_intent>().kind(flecs::OnUpdate).each(
        [this](flecs::entity entity, over_time_effect& effect, harmable& target) {
            const auto* actorStats = entity.try_get<stats>();
            const std::string_view actorName = actorStats ? std::string_view(actorStats->name) : std::string_view("Unknown");
            const auto change = advanceHealingEffect(effect, actorName);
            if (effect.elapsed_turns >= effect.duration)
                entity.remove<over_time_effect>();
            if (change.value)
                applyHealthChange(entity, target, change.value, change.msg);
        });

    // Starting equipment is applied once to each spawned actor.
    for (auto entity : m_entities) {
        const auto equipment = entity.get<inventory>();
        for (const auto& item : equipment.item_list) {
            if (!item.equipped)
                continue;
            for (const auto& effect : item.equip_effects) {
                if (effect.type == rl::effect_type::heal_over_time) {
                    entity.set<over_time_effect>({ effect.value, effect.duration, effect.period, effect.chance, item.name });
                } else if (effect.type == rl::effect_type::damage || effect.type == rl::effect_type::restore_health) {
                    const int roll = std::max(0, dice::roll(effect.value));
                    const bool healing = effect.type == rl::effect_type::restore_health;
                    applyHealthChange(entity, entity.get_mut<harmable>(), healing ? -roll : roll,
                        fmt::format("{} {} {} from equipping {}", entity.get<stats>().name,
                            healing ? "healed for" : "took", roll, item.name));
                    if (!entity.is_alive())
                        break;
                }
            }
            if (!entity.is_alive())
                break;
        }
    }

    m_world.system<>("PlayerTookAction").with<action_intent>().with<player_controlled>().kind(flecs::OnUpdate).each([this](flecs::entity player) {
        const auto* playerHarm = player.try_get<harmable>();
        if (player.is_alive() && (!playerHarm || playerHarm->cur_hp > 0)) {
            for (auto& actor : this->m_entities) {
                if (!actor.is_alive() || !actor.has<ai_controlled>())
                    continue;
                if (const auto* harm = actor.try_get<harmable>(); harm && harm->cur_hp <= 0)
                    continue;
                actor.stage(player).add<action_intent>();
            }
            updatePlayerVisibility();
        }

        this->m_ui_update = true;
        player.remove<action_intent>();
    });

    m_world.system<const perceptive>("ActionSystem").with<action_intent>().with<ai_controlled>().kind(flecs::OnUpdate).each(
        [this](flecs::entity e, const perceptive& percept) {
            const auto* playerHarm = m_player.try_get<harmable>();
            if (!m_player.is_alive() || (playerHarm && playerHarm->cur_hp <= 0)) {
                e.remove<action_intent>();
                return;
            }
            const auto& loc = e.get<location>();
            const auto& player_loc = m_player.get<location>().cur_loc;
            const int dx = player_loc.x - loc.cur_loc.x;
            const int dy = player_loc.y - loc.cur_loc.y;
            const int distance = std::abs(dx) + std::abs(dy);
            if (distance <= percept.sight_radius) {
                // Move towards player, prefer cardinal directions (no diagonal)
                int step_x = 0;
                int step_y = 0;
                if (std::abs(dx) > std::abs(dy))
                    step_x = (dx != 0) ? (dx / std::abs(dx)) : 0;
                else if (dy != 0)
                    step_y = (dy / std::abs(dy));
                e.set<direction_intent>({ step_x, step_y });
            }
            e.remove<action_intent>();
        }
    );

    m_world.system<location, const direction_intent>("MovementSystem").kind(flecs::OnUpdate).each(
        [this](flecs::entity entity, location&, const direction_intent& intent) {
            rl::tryMove(*m_map1, entity, { intent.x, intent.y }, *m_abilities.getAbility("Attack"), m_entities);
            entity.remove<direction_intent>();
        });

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
            core::application::get().postMessage({ "ui_layer", HudSnapshot{
                m_player.get<stats>(), m_player.get<harmable>(), m_player.get<mana>(), m_player.get<stamina>()
            } });
        }
        this->m_ui_update = false;
    });

    const auto window = app.getWindowSize();
    onResize(window.x, window.y);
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
        } else if (e->key.scancode == SDL_SCANCODE_1) {
            auto* ab = m_abilities.getAbility("Fireball");
            if (!ab)
                return false;

            if (!rl::canPayAbilityCost(m_player, *ab)) {
                core::application::get().postMessage({
                    "ui_layer",
                    fmt::format("Not enough resources to use {}.", ab->name)
                });
                return false;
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
                core::application::get().getMouseState(mx, my);
                handleRangedTargeting(mx, my);
                return true;
            }

            if (const auto* loc = m_player.try_get<location>()) {
                const auto targetTile = loc->move_queue.empty() ? loc->cur_loc : loc->move_queue.back();
                m_player_actions.push_back({ rl::player_action::type::cast, targetTile, ab });
                return true;
            }
            return false;
        } else if (e->key.scancode == SDL_SCANCODE_2) {
            // Use ability bound to '2'.
            spdlog::debug("Using ability 2");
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
    core::app_message msg;
    if(core::application::get().pollMessage("game_layer", msg)) {
        spdlog::debug("unprocessed message for game_layer");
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

    // Game Over if the player is dead.
    if (!m_player.is_alive()) {
        if (!m_dead_message) {
            spdlog::info("You are dead! Game Over.");
            m_dead_message = true;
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
