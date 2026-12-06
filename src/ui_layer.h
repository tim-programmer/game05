#pragma once 

#include <memory>

#include "layer.h"

#include <RmlUi/Core.h>
#include <nlohmann/json.hpp>
#include <SDL3/SDL_scancode.h>

class RenderInterface_GL3;

#include "components/stats.h"
#include "components/harmable.h"
#include "components/mana.h"
#include "components/stamina.h"

#include "ui_drag_listener.h"
#include "ui_spellbook.h"

struct GameOver;

class HoverListener : public Rml::EventListener
{
public:
    HoverListener(const std::string& target_id, Rml::Element* target, const std::string& popup_id, Rml::Element* popup);
    ~HoverListener() override;
    void ProcessEvent(Rml::Event& event) override;
private:
    void ShowPopup();
    void HidePopup();

    std::string m_target_id;
    std::string m_popup_id;
    Rml::Element* m_target{ nullptr };
    Rml::Element* m_popup{ nullptr };
    bool m_hovering{ false };
};

using HoverListenerPtr = std::unique_ptr<HoverListener>;

struct test_event_listener : public Rml::EventListener
{
    test_event_listener() = default;
    ~test_event_listener() = default;
    void ProcessEvent(Rml::Event& event) override
    {
        const Rml::String event_type = event.GetType();
        Rml::Element* current = event.GetCurrentElement();
        spdlog::warn("test_event_listener: element: {}, event: {}", current->GetId(), event.GetType());
    }
};


class ui_layer final : public core::layer 
{
public:
    ui_layer(std::string_view name, const nlohmann::json& game_data);
    ~ui_layer();
    bool onEvent(const core::event& evt, bool swallowed) override;
    void onUpdate(double delta) override;
    void onRender() override;
    void onResize(int width, int height) override;
private:
    void fillHotbar(const nlohmann::json& game_data);
    void showGameOver(const GameOver&);
    bool handleHotbarKey(SDL_Scancode, bool repeat);
    glm::vec2 m_pointer_scale{ 1.0f };
    std::unique_ptr<RenderInterface_GL3> m_render_interface;
    Rml::Context* m_context{ nullptr };
    /// Core UI document.
    Rml::ElementDocument* m_document{ nullptr };
    bool m_rml_initialized{ false };

    stats m_player_stats;
    derived_stats m_player_derived_stats;
    harmable m_player_harmable;
    mana m_player_mana;
    stamina m_player_stamina;
    uint64_t m_player_copper{ 0 };
    Rml::DataModelHandle m_player_data_model;
    
    std::vector<HoverListenerPtr> m_hover_listeners;

    std::vector<std::string> m_log_entries;
    Rml::DataModelHandle m_log_data_model;

    bool m_spellbook_open{ false };
    bool m_menu_open{ false };
    bool m_game_over_shown{ false };

    // used for dragging UI items from one container to another
    ui_drag_listener_ptr m_sp_dragging;

    std::unique_ptr<ui::spellbook> m_spellbook;

    test_event_listener m_test;
};