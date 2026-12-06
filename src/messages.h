#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

#include "application.h"
#include "hud_snapshot.h"

/// UI to game: use the ability bound to a hotbar slot.
struct UseAbility {
    std::string name;
};

/// Game to UI: the player died and the run is over.
struct GameOver {
    size_t turns { 0 };
    int experience { 0 };
    uint64_t copper { 0 };
};

/// UI to game: start a new run after a game over.
struct RestartRun { };

/// Everything the game sends to the UI. A plain string is a log line.
using ui_message = std::variant<std::string, HudSnapshot, GameOver>;
/// Everything the UI sends to the game.
using game_message = std::variant<UseAbility, RestartRun>;

// The engine's queue is type-erased; these keep game messages to the two types above.
inline void postToUi(ui_message message) { core::application::get().postMessage({ "ui_layer", std::move(message) }); }
inline void postToGame(game_message message) { core::application::get().postMessage({ "game_layer", std::move(message) }); }

/// Builds a visitor from lambdas, so std::visit fails to compile if a message type is unhandled.
template<typename... Handlers>
struct overloaded : Handlers... {
    using Handlers::operator()...;
};
