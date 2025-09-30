#pragma once 

#include <flecs.h>
#include <nlohmann/json.hpp>

#include "layer.h"

class game_layer final : public core::layer 
{
public:
    explicit game_layer(const nlohmann::json& game_data);

    void onEvent(const core::event& evt);
    void onUpdate(double delta);
    void onRender();
private:
    nlohmann::json m_game_data;
    flecs::world m_world;
    flecs::entity m_player;
    flecs::entity m_enemy1;
};