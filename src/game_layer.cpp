#include <SDL3/SDL_events.h>
#include <spdlog/spdlog.h>

#include <core_util.h>
#include <tr/resource.h>

#include "rl/rl_map.h"

#include "game_layer.h"

struct position {
    float x, y;
};
 
struct velocity {
    float x, y;
};

struct health {
    int hp;
    int max_hp;
};

struct drawable {
};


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

WrenVM* game_layer::createWrenVM()
{
    WrenConfiguration config;
    wrenInitConfiguration(&config);
    config.writeFn = &game_layer::wrenWriteFn;
    config.errorFn = &game_layer::wrenErrorFn;
    return wrenNewVM(&config);
}

game_layer::game_layer(const nlohmann::json& game_data)
    : m_game_data(game_data)
    , m_vm(createWrenVM(), wrenFreeVM)
{
    m_file_notifier.watch(tr::resource::get_resource_path());

    const char* module = "main";
    const char* script = "System.print(\"I am running in a VM!\")";

    WrenInterpretResult result = wrenInterpret(m_vm.get(), module, script);

    switch (result) {
        case WREN_RESULT_COMPILE_ERROR: spdlog::error("Compile Error!");  break;
        case WREN_RESULT_RUNTIME_ERROR: spdlog::error("Runtime Error!");  break;
        case WREN_RESULT_SUCCESS:       spdlog::info("Success!");        break;
    }

    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////
    // RL TESTING

    rl::dungeon_map map1;
    nlohmann::json map_control = tr::resource::load_json("map.json");
    map1.generate(map_control.value("width", 128), map_control.value("height", 128), map_control);
    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////

    m_player = m_world.entity("Player")
        .set<rl::map_location>( map1.get_spawn_points().front() )
        .set<health>({ 100, 100 })
        //.set<font_sprite>({ square_font, '@' })
    ;

    m_enemy1 = m_world.entity("Enemy")
        .set<position>({ 0.0f, 0.0f })
        .set<health>({ 100, 100 });

    m_world.system<position, const velocity>("Move")
        .each([](flecs::entity e, position& pos, const velocity& vel) {
            pos.x += vel.x;
            pos.y += vel.y;
            spdlog::info("Entity {} moved to ({}, {})", e.id(), pos.x, pos.y);
        });

    m_world.system<health, int>("Damage")
        .each([](flecs::entity e, health& h, int damage) {
            if(h.hp > 0) {
                h.hp -= damage;
                spdlog::info("Entity {} took damage, new health: {}/{}", e.id(), h.hp, h.max_hp);
            } else {
                spdlog::info("Entity {} is already dead", e.id());
            }
        });
}

void game_layer::onEvent(const core::event& evt)
{
    const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());

    if(e->type == SDL_EVENT_KEY_UP) {
        if(e->key.scancode == SDL_SCANCODE_W || e->key.scancode == SDL_SCANCODE_UP) {
            m_player.get_mut<rl::map_location>().y -= 1;
        } else if(e->key.scancode == SDL_SCANCODE_S || e->key.scancode == SDL_SCANCODE_DOWN) {
            m_player.get_mut<rl::map_location>().y += 1;
        } else if(e->key.scancode == SDL_SCANCODE_A || e->key.scancode == SDL_SCANCODE_LEFT) {
            m_player.get_mut<rl::map_location>().x -= 1;
        } else if(e->key.scancode == SDL_SCANCODE_D || e->key.scancode == SDL_SCANCODE_RIGHT) {
            m_player.get_mut<rl::map_location>().x += 1;
        }
    }
}

void game_layer::onUpdate(double delta)
{
    (void) delta;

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

    const bool progress = m_world.progress(static_cast<ecs_ftime_t>(delta));
    if(!progress) {
        log_throw("ECS progress failed, exiting.");
    }
}

void game_layer::onRender()
{

}
