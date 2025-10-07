#pragma once 

#include <flecs.h>
#include <nlohmann/json.hpp>
#include "wren.hpp"

#include "file_notifier.h"
#include "layer.h"

class game_layer final : public core::layer 
{
public:
    explicit game_layer(const nlohmann::json& game_data);

    void onEvent(const core::event& evt);
    void onUpdate(double delta);
    void onRender();
private:
    WrenVM* createWrenVM();
    static void wrenWriteFn(WrenVM* vm, const char* text);
    static void wrenErrorFn(WrenVM* vm, WrenErrorType errorType, const char* module, const int line, const char* msg);
    
    nlohmann::json m_game_data;
    flecs::world m_world;
    flecs::entity m_player;
    flecs::entity m_enemy1;

    std::unique_ptr<WrenVM, void(*)(WrenVM*)> m_vm;
    file_notifier m_file_notifier;
};