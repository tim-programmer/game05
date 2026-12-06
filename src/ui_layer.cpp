#include <spdlog/spdlog.h>

#include <RmlUi_Backend.h>
#include <RmlUi_Renderer_GL3.h>

#include "application.h"
#include "ui_layer.h"
#include "hud_snapshot.h"
#include "messages.h"
#include "viewport_layout.h"
#include "tr/resource.h"
#include "core_util.h"

namespace {

std::unique_ptr<RenderInterface_GL3> createRmlRenderInterface()
{
    auto& gfx = core::application::get().getGraphics();
    if (gfx.getApi() == tr::graphics_api::api::opengl)
        return std::make_unique<RenderInterface_GL3>();
    log_throw("RmlUi RenderInterface not implemented for graphics API: {}", gfx.api_name());
}

int sdlMouseButtonToRml(Uint8 button)
{
    switch (button) {
    case SDL_BUTTON_LEFT:
        return 0;
    case SDL_BUTTON_RIGHT:
        return 1;
    case SDL_BUTTON_MIDDLE:
        return 2;
    default:
        return static_cast<int>(button) - 1;
    }
}

}

Rml::Input::KeyIdentifier SDLScancodeToRmlKeyIdentifier(SDL_Scancode scancode)
{
    using KI = Rml::Input::KeyIdentifier;
    switch(scancode) {
        case SDL_SCANCODE_ESCAPE:       return KI::KI_ESCAPE;
        case SDL_SCANCODE_SPACE:        return KI::KI_SPACE;
        case SDL_SCANCODE_0:            return KI::KI_0;
        case SDL_SCANCODE_1:            return KI::KI_1;
        case SDL_SCANCODE_2:            return KI::KI_2;
        case SDL_SCANCODE_3:            return KI::KI_3;
        case SDL_SCANCODE_4:            return KI::KI_4;
        case SDL_SCANCODE_5:            return KI::KI_5;
        case SDL_SCANCODE_6:            return KI::KI_6;
        case SDL_SCANCODE_7:            return KI::KI_7;
        case SDL_SCANCODE_8:            return KI::KI_8;
        case SDL_SCANCODE_9:            return KI::KI_9;
        case SDL_SCANCODE_A:            return KI::KI_A;
        case SDL_SCANCODE_B:            return KI::KI_B;
        case SDL_SCANCODE_C:            return KI::KI_C;
        case SDL_SCANCODE_D:            return KI::KI_D;
        case SDL_SCANCODE_E:            return KI::KI_E;
        case SDL_SCANCODE_F:            return KI::KI_F;
        case SDL_SCANCODE_G:            return KI::KI_G;
        case SDL_SCANCODE_H:            return KI::KI_H;
        case SDL_SCANCODE_I:            return KI::KI_I;
        case SDL_SCANCODE_J:            return KI::KI_J;
        case SDL_SCANCODE_K:            return KI::KI_K;
        case SDL_SCANCODE_L:            return KI::KI_L;
        case SDL_SCANCODE_M:            return KI::KI_M;
        case SDL_SCANCODE_N:            return KI::KI_N;
        case SDL_SCANCODE_O:            return KI::KI_O;
        case SDL_SCANCODE_P:            return KI::KI_P;
        case SDL_SCANCODE_Q:            return KI::KI_Q;
        case SDL_SCANCODE_R:            return KI::KI_R;
        case SDL_SCANCODE_S:            return KI::KI_S;
        case SDL_SCANCODE_T:            return KI::KI_T;
        case SDL_SCANCODE_U:            return KI::KI_U;
        case SDL_SCANCODE_V:            return KI::KI_V;
        case SDL_SCANCODE_W:            return KI::KI_W;
        case SDL_SCANCODE_X:            return KI::KI_X;
        case SDL_SCANCODE_Y:            return KI::KI_Y;
        case SDL_SCANCODE_Z:            return KI::KI_Z;
        case SDL_SCANCODE_SEMICOLON:    return KI::KI_OEM_1;
        case SDL_SCANCODE_EQUALS:       return KI::KI_OEM_PLUS;
        case SDL_SCANCODE_COMMA:        return KI::KI_OEM_COMMA;
        case SDL_SCANCODE_MINUS:        return KI::KI_OEM_MINUS;
        case SDL_SCANCODE_PERIOD:       return KI::KI_OEM_PERIOD;
        case SDL_SCANCODE_SLASH:        return KI::KI_OEM_2;
        case SDL_SCANCODE_GRAVE:        return KI::KI_OEM_3;
        case SDL_SCANCODE_LEFTBRACKET:  return KI::KI_OEM_4;
        case SDL_SCANCODE_BACKSLASH:    return KI::KI_OEM_5;
        case SDL_SCANCODE_RIGHTBRACKET: return KI::KI_OEM_6;
        case SDL_SCANCODE_APOSTROPHE:   return KI::KI_OEM_7;
        case SDL_SCANCODE_KP_0:         return KI::KI_NUMPAD0;
        case SDL_SCANCODE_KP_1:         return KI::KI_NUMPAD1;
        case SDL_SCANCODE_KP_2:         return KI::KI_NUMPAD2;
        case SDL_SCANCODE_KP_3:         return KI::KI_NUMPAD3;
        case SDL_SCANCODE_KP_4:         return KI::KI_NUMPAD4;
        case SDL_SCANCODE_KP_5:         return KI::KI_NUMPAD5;
        case SDL_SCANCODE_KP_6:         return KI::KI_NUMPAD6;
        case SDL_SCANCODE_KP_7:         return KI::KI_NUMPAD7;
        case SDL_SCANCODE_KP_8:         return KI::KI_NUMPAD8;
        case SDL_SCANCODE_KP_9:         return KI::KI_NUMPAD9;
        case SDL_SCANCODE_KP_ENTER:     return KI::KI_NUMPADENTER;
        case SDL_SCANCODE_KP_MULTIPLY:  return KI::KI_MULTIPLY;
        case SDL_SCANCODE_KP_PLUS:      return KI::KI_ADD;
        case SDL_SCANCODE_KP_MINUS:     return KI::KI_SUBTRACT;
        case SDL_SCANCODE_KP_PERIOD:    return KI::KI_DECIMAL;
        case SDL_SCANCODE_KP_DIVIDE:    return KI::KI_DIVIDE;
        case SDL_SCANCODE_KP_EQUALS:    return KI::KI_OEM_NEC_EQUAL;
        case SDL_SCANCODE_BACKSPACE:    return KI::KI_BACK;
        case SDL_SCANCODE_TAB:          return KI::KI_TAB;
        case SDL_SCANCODE_CLEAR:        return KI::KI_CLEAR;
        case SDL_SCANCODE_RETURN:       return KI::KI_RETURN;
        case SDL_SCANCODE_PAUSE:        return KI::KI_PAUSE;
        case SDL_SCANCODE_CAPSLOCK:     return KI::KI_CAPITAL;
        case SDL_SCANCODE_PAGEUP:       return KI::KI_PRIOR;
        case SDL_SCANCODE_PAGEDOWN:     return KI::KI_NEXT;
        case SDL_SCANCODE_END:          return KI::KI_END;
        case SDL_SCANCODE_HOME:         return KI::KI_HOME;
        case SDL_SCANCODE_LEFT:         return KI::KI_LEFT;
        case SDL_SCANCODE_UP:           return KI::KI_UP;
        case SDL_SCANCODE_RIGHT:        return KI::KI_RIGHT;
        case SDL_SCANCODE_DOWN:         return KI::KI_DOWN;
        case SDL_SCANCODE_INSERT:       return KI::KI_INSERT;
        case SDL_SCANCODE_DELETE:       return KI::KI_DELETE;
        case SDL_SCANCODE_HELP:         return KI::KI_HELP;
        case SDL_SCANCODE_F1:           return KI::KI_F1;
        case SDL_SCANCODE_F2:           return KI::KI_F2;
        case SDL_SCANCODE_F3:           return KI::KI_F3;
        case SDL_SCANCODE_F4:           return KI::KI_F4;
        case SDL_SCANCODE_F5:           return KI::KI_F5;
        case SDL_SCANCODE_F6:           return KI::KI_F6;
        case SDL_SCANCODE_F7:           return KI::KI_F7;
        case SDL_SCANCODE_F8:           return KI::KI_F8;
        case SDL_SCANCODE_F9:           return KI::KI_F9;
        case SDL_SCANCODE_F10:          return KI::KI_F10;
        case SDL_SCANCODE_F11:          return KI::KI_F11;
        case SDL_SCANCODE_F12:          return KI::KI_F12;
        case SDL_SCANCODE_F13:          return KI::KI_F13;
        case SDL_SCANCODE_F14:          return KI::KI_F14;
        case SDL_SCANCODE_F15:          return KI::KI_F15;
        case SDL_SCANCODE_NUMLOCKCLEAR: return KI::KI_NUMLOCK;
        case SDL_SCANCODE_SCROLLLOCK:   return KI::KI_SCROLL;
        case SDL_SCANCODE_LSHIFT:       return KI::KI_LSHIFT;
        case SDL_SCANCODE_RSHIFT:       return KI::KI_RSHIFT;
        case SDL_SCANCODE_LCTRL:        return KI::KI_LCONTROL;
        case SDL_SCANCODE_RCTRL:        return KI::KI_RCONTROL;
        case SDL_SCANCODE_LALT:         return KI::KI_LMENU;
        case SDL_SCANCODE_RALT:         return KI::KI_RMENU;
        case SDL_SCANCODE_LGUI:         return KI::KI_LMETA;
        case SDL_SCANCODE_RGUI:         return KI::KI_RMETA;
        case SDL_SCANCODE_NONUSHASH:    return KI::KI_OEM_102;
        case SDL_SCANCODE_POWER:        return KI::KI_POWER;
        case SDL_SCANCODE_SLEEP:        return KI::KI_SLEEP;
        // Add more key mappings as needed
        default:
            return KI::KI_UNKNOWN;
    }
}

HoverListener::HoverListener(const std::string& target_id, Rml::Element* target, const std::string& popup_id, Rml::Element* popup)
    : m_target_id(target_id)
    , m_popup_id(popup_id)
    , m_target(target)
    , m_popup(popup)
{
    if (!target || !popup) {
        spdlog::warn("Failed to find target ({}) or popup ({}) element for hover popup setup", target_id, popup_id);
        return;
    }

    target->AddEventListener("mouseover", this, false);
    target->AddEventListener("mouseout", this, false);

    popup->AddEventListener("mouseover", this, false);
    popup->AddEventListener("mouseout", this, false);
}

HoverListener::~HoverListener()
{
    if(m_target) {
        m_target->RemoveEventListener("mouseover", this, false);
        m_target->RemoveEventListener("mouseout", this, false);
    }
    if(m_popup) {
        m_popup->RemoveEventListener("mouseover", this, false);
        m_popup->RemoveEventListener("mouseout", this, false);
    }
}

void HoverListener::ProcessEvent(Rml::Event& event)
{
    const Rml::String event_type = event.GetType();
    Rml::Element* current = event.GetCurrentElement();

    if(current == m_target || current == m_popup) {
        if(event_type == "mouseover" && !m_hovering)
        {
            m_hovering = true;
            ShowPopup();
        }
        else if(event_type == "mouseout" && m_hovering)
        {
            m_hovering = false;
            HidePopup();
        }
    }
}

void HoverListener::ShowPopup()
{
    if(!m_target || !m_popup) {
        spdlog::warn("ShowPopup called but target or popup element is missing");
        return;
    }

    // Compute absolute position of the target to position the popup.
    Rml::Vector2f offset = m_target->GetAbsoluteOffset(Rml::BoxArea::Border);

    // Position popup to the right of the target by default. Adjust as needed.
    float left = offset.x - m_popup->GetClientWidth();
    float top  = offset.y;

    // If you'd like to clamp the popup so it doesn't go off-screen, you can query the context size here.

    // Apply inline styles for positioning. We leave display toggling to a CSS class
    // but update left/top through the style attribute so we can place it precisely.
    std::string style = "left:" + std::to_string((int)std::round(left)) + "px; "
                        + "top:"  + std::to_string((int)std::round(top))  + "px;"
    // Add a visible class to show it (CSS controls display/visibility).
                        + "display:block;";

    m_popup->SetAttribute("style", style);
}

void HoverListener::HidePopup()
{
    if(!m_popup) {
        return;
    }

    m_popup->SetAttribute("style", "display:none;");
}

ui_layer::ui_layer(std::string_view name, const nlohmann::json& game_data)
    : core::layer(name)
{
    auto& app{ core::application::get() };
    auto size{ app.getFramebufferSize() };

    m_render_interface = createRmlRenderInterface();
    m_render_interface->SetViewport(size.x, size.y);

    Rml::SetRenderInterface(m_render_interface.get());
    Rml::Initialise();
    m_rml_initialized = true;
    m_context = Rml::CreateContext("main", Rml::Vector2i(size.x, size.y));

    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/LatoLatin-Regular.ttf");
    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/NotoEmoji-Regular.ttf");
    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/casual-dragon/casual-dragon-monospaced.otf");
    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/dungeon-grunge.otf");
    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/Tiny RPG - Vampire Ire.ttf");
    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/Inika/Inika-Bold.ttf");
    Rml::LoadFontFace(tr::resource::get_resource_path() + "/fonts/Inika/Inika-Regular.ttf");

    Rml::DataModelConstructor player_data_model = m_context->CreateDataModel("player");
    if(player_data_model) {
        player_data_model.Bind("name", &m_player_stats.name);
        player_data_model.Bind("race", &m_player_stats.race);
        player_data_model.Bind("age", &m_player_stats.age);
        player_data_model.Bind("strength", &m_player_stats.str);
        player_data_model.Bind("dexterity", &m_player_stats.dex);
        player_data_model.Bind("constitution", &m_player_stats.con);
        player_data_model.Bind("intelligence", &m_player_stats.intel);
        player_data_model.Bind("wisdom", &m_player_stats.wis);
        player_data_model.Bind("charisma", &m_player_stats.cha);
        player_data_model.Bind("health", &m_player_harmable.cur_hp);
        player_data_model.Bind("max_health", &m_player_harmable.max_hp);
        player_data_model.Bind("mana", &m_player_mana.cur_mana);
        player_data_model.Bind("max_mana", &m_player_mana.max_mana);
        player_data_model.Bind("stamina", &m_player_stamina.cur_stamina);
        player_data_model.Bind("max_stamina", &m_player_stamina.max_stamina);
        player_data_model.Bind("experience", &m_player_stats.experience);
        player_data_model.Bind("copper", &m_player_copper);

        player_data_model.Bind("physical_critical_strike_chance", &m_player_derived_stats.physical_critical_strike_chance);
        player_data_model.Bind("physical_critical_strike_damage", &m_player_derived_stats.physical_critical_strike_damage);
        player_data_model.Bind("physical_damage_modifier", &m_player_derived_stats.physical_damage_modifier);
        player_data_model.Bind("physical_evasion", &m_player_derived_stats.physical_evasion); 

        player_data_model.Bind("magical_critical_strike_chance", &m_player_derived_stats.magical_critical_strike_chance);
        player_data_model.Bind("magical_critical_strike_damage", &m_player_derived_stats.magical_critical_strike_damage);
        player_data_model.Bind("magical_damage_modifier", &m_player_derived_stats.magical_damage_modifier);
        player_data_model.Bind("magical_evasion", &m_player_derived_stats.magical_evasion); 

        m_player_data_model = player_data_model.GetModelHandle();
    }
    
    Rml::DataModelConstructor log_data_model = m_context->CreateDataModel("log");
    if(log_data_model) {
        log_data_model.RegisterArray<std::vector<std::string>>();
        log_data_model.Bind("entries", &m_log_entries);
        m_log_data_model = log_data_model.GetModelHandle();
    }

    // Spellbook data model, needs to go before loading the document so it's available when the document is parsed.
    std::vector<ui::spellbook::spell> spells;
    for (const auto& [abilityName, ability] : game_data.value("abilities", nlohmann::json::object()).items())
        spells.push_back({ abilityName, ability.value("icon", ""), ability.value("description", "") });
    m_spellbook = std::make_unique<ui::spellbook>(m_context, std::move(spells));

    m_document = m_context->LoadDocument(tr::resource::get_resource_path() + "/ui.rml");
    if (!m_document) {
        Rml::Shutdown();
        m_rml_initialized = false;
        log_throw("Failed to load RmlUi document");
    }
    const auto window = app.getWindowSize();
    onResize(window.x, window.y);
    m_document->Show();

    std::map<std::string, std::string> popup_mappings{
        { "strength", "popup-strength" },
        { "dexterity", "popup-dexterity" },
        { "constitution", "popup-constitution" },
        { "intelligence", "popup-intelligence" },
        { "wisdom", "popup-wisdom" },
        { "charisma", "popup-charisma" }
    };
    for(auto& [target, popup] : popup_mappings) {
        m_hover_listeners.emplace_back(std::make_unique<HoverListener>(target, m_document->GetElementById(target), popup, m_document->GetElementById(popup)));
    }

    m_sp_dragging = std::make_unique<drag_listener>();
    drag_listener::registerDraggableContainer(m_sp_dragging.get(), m_document->GetElementById("spellbook-inner-left"), "hotbar-slot");
    drag_listener::registerDraggableContainer(m_sp_dragging.get(), m_document->GetElementById("spellbook-inner-right"), "hotbar-slot");
    // Add everything in the "hotbar-slot" class as draggable.
    Rml::ElementList slots;
    m_document->GetElementsByClassName(slots, "hotbar-slot");
    for(auto el : slots) {
        drag_listener::registerDraggableContainer(m_sp_dragging.get(), el, "hotbar-slot");
    }

    fillHotbar(game_data);

    // Set the spellbook element for the spellbook UI, needs to go after loading the document.
    m_spellbook->setSpellbookElement(m_document->GetElementById("spellbook-inner-left"));
    if (auto* prev_page = m_document->GetElementById("sb-controls-prev"))
        prev_page->AddEventListener(Rml::EventId::Click, m_spellbook.get(), false);
    if (auto* next_page = m_document->GetElementById("sb-controls-next"))
        next_page->AddEventListener(Rml::EventId::Click, m_spellbook.get(), false);

    m_document->AddEventListener(Rml::EventId::Keydown, &m_test);
    m_document->AddEventListener(Rml::EventId::Keyup, &m_test);
    
    // Attach click listener to hotbar slot
    auto hotbar_slot_1 = m_document->GetElementById("hotbar-slot-1");
    if(hotbar_slot_1) {
        spdlog::info("Attaching click listener to hotbar-slot-1");
        hotbar_slot_1->AddEventListener(Rml::EventId::Click, &m_test, false);
        hotbar_slot_1->AddEventListener(Rml::EventId::Mousedown, &m_test, false);
        hotbar_slot_1->AddEventListener(Rml::EventId::Mouseup, &m_test, false);
    } else {
        spdlog::error("Failed to find hotbar-slot-1 element!");
    }
}

bool ui_layer::onEvent(const core::event& evt, bool swallowed)
{
    const SDL_Event* e = static_cast<const SDL_Event*>(evt.getEvent());
    if(swallowed || e == nullptr) {
        return swallowed;
    }

    auto mod_state = SDL_GetModState();
    // convert to RmlUI modifier state.
    unsigned rml_mod_state = 0;
    if(mod_state & SDL_KMOD_SHIFT)  { rml_mod_state |= Rml::Input::KM_SHIFT; }
    if(mod_state & SDL_KMOD_CTRL)   { rml_mod_state |= Rml::Input::KM_CTRL; }
    if(mod_state & SDL_KMOD_ALT)    { rml_mod_state |= Rml::Input::KM_ALT; }
    if(mod_state & SDL_KMOD_GUI)    { rml_mod_state |= Rml::Input::KM_META; }
    if(mod_state & SDL_KMOD_CAPS)   { rml_mod_state |= Rml::Input::KM_CAPSLOCK; }
    if(mod_state & SDL_KMOD_NUM)    { rml_mod_state |= Rml::Input::KM_NUMLOCK; }
    if(mod_state & SDL_KMOD_SCROLL) { rml_mod_state |= Rml::Input::KM_SCROLLLOCK; }

    switch(e->type) {
        case SDL_EVENT_WINDOW_RESIZED:
            // m_context->SetDimensions(Rml::Vector2i(e->window.data1, e->window.data2));
            break;
        case SDL_EVENT_MOUSE_MOTION:
            swallowed |= !m_context->ProcessMouseMove(e->motion.x * m_pointer_scale.x, e->motion.y * m_pointer_scale.y, rml_mod_state);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            spdlog::debug("Mouse button down: {} at ({}, {})", static_cast<int>(e->button.button), e->button.x, e->button.y);
            m_context->ProcessMouseMove(e->button.x * m_pointer_scale.x, e->button.y * m_pointer_scale.y, rml_mod_state);
            swallowed |= !m_context->ProcessMouseButtonDown(sdlMouseButtonToRml(e->button.button), rml_mod_state);
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            spdlog::debug("Mouse button up: {} at ({}, {})", static_cast<int>(e->button.button), e->button.x, e->button.y);
            m_context->ProcessMouseMove(e->button.x * m_pointer_scale.x, e->button.y * m_pointer_scale.y, rml_mod_state);
            swallowed |= !m_context->ProcessMouseButtonUp(sdlMouseButtonToRml(e->button.button), rml_mod_state);
            break;
        case SDL_EVENT_TEXT_INPUT:
            swallowed |= !m_context->ProcessTextInput(e->text.text);
            break;
        case SDL_EVENT_KEY_DOWN: {
            if (m_game_over_shown) {
                // Only Enter does anything on the game-over screen.
                if (e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER) {
                    if (auto* panel = m_document->GetElementById("game-over"))
                        panel->SetAttribute("style", "display: none;");
                    m_game_over_shown = false;
                    core::application::get().postMessage({ "game_layer", RestartRun {} });
                }
                swallowed = true;
                break;
            }
            if (handleHotbarKey(e->key.scancode, e->key.repeat)) {
                swallowed = true;
                break;
            }
            if (e->key.scancode == SDL_SCANCODE_P) {
                auto* spellbook = m_document->GetElementById("sb-container");
                if (spellbook) {
                    if (m_spellbook_open) {
                        spellbook->SetAttribute("style", "display: none;");
                        m_spellbook_open = false;
                    } else {
                        spellbook->SetAttribute("style", "display: block;");
                        m_spellbook_open = true;
                    }
                    swallowed = true;
                } else {
                    spdlog::warn("Spellbook element not found");
                }
                break;
            } else if (e->key.scancode == SDL_SCANCODE_ESCAPE) {
                if (m_spellbook_open) {
                    if (auto* spellbook = m_document->GetElementById("sb-container")) {
                        spellbook->SetAttribute("style", "display: none;");
                        m_spellbook_open = false;
                        swallowed = true;
                    }
                } else if (auto* menu = m_document->GetElementById("menu")) {
                    if (m_menu_open) {
                        menu->SetAttribute("style", "display: none;");
                        m_menu_open = false;
                    } else {
                        menu->SetAttribute("style", "display: block;");
                        m_menu_open = true;
                    }
                    swallowed = true;
                }
                break;
            }
            auto key_identifier = SDLScancodeToRmlKeyIdentifier(e->key.scancode);
            swallowed |= !m_context->ProcessKeyDown(key_identifier, rml_mod_state);
            break;
        }
        case SDL_EVENT_KEY_UP: {
            auto key_identifier = SDLScancodeToRmlKeyIdentifier(e->key.scancode);
            swallowed |= !m_context->ProcessKeyUp(key_identifier, rml_mod_state);
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL:
            swallowed |= !m_context->ProcessMouseWheel(Rml::Vector2f(e->wheel.x, -e->wheel.y), rml_mod_state);
            break;
        default: break;
    }

    return swallowed;
}

void ui_layer::onUpdate(double delta)
{
    (void) delta;

    bool may_need_scroll{ false };

    for (auto& msg : core::application::get().takeMessages("ui_layer")) {
        if (auto* text = std::any_cast<std::string>(&msg.m_message)) {
            m_log_entries.push_back(std::move(*text));
            may_need_scroll = true;
        } else if (auto* text = std::any_cast<const char*>(&msg.m_message)) {
            m_log_entries.emplace_back(*text);
            may_need_scroll = true;
        } else if (const auto* over = std::any_cast<GameOver>(&msg.m_message)) {
            showGameOver(*over);
        } else if (const auto* snapshot = std::any_cast<HudSnapshot>(&msg.m_message)) {
            m_player_stats = snapshot->attributes;
            m_player_derived_stats = compute_derived_stats(m_player_stats);
            m_player_harmable = snapshot->health;
            m_player_mana = snapshot->magic;
            m_player_stamina = snapshot->energy;
            m_player_copper = snapshot->copper;
            if (m_player_data_model)
                m_player_data_model.DirtyAllVariables();
        } else {
            spdlog::warn("ui_layer: unknown message type {}", msg.m_message.type().name());
        }
    }
    if (may_need_scroll && m_log_data_model)
        m_log_data_model.DirtyVariable("entries");

    if(may_need_scroll) {
        // Force scroll to bottom of log window.
        // XXX we need to adjust this if the scroll position isn't at the bottom already.
        Rml::ElementList bottom_panels;
        auto doc = m_context->GetDocument(0);
        if(doc) {
            doc->GetElementsByClassName(bottom_panels, "bottom-panel");
            for(auto& panel : bottom_panels) {
                panel->ScrollTo(Rml::Vector2f(0, panel->GetScrollHeight()), Rml::ScrollBehavior::Instant);
            }
        }
    }

    m_spellbook->updateVisible();

    // m_ui->onUpdate(delta);

    m_context->Update();
}

void ui_layer::fillHotbar(const nlohmann::json& game_data)
{
    // Slots are numbered 1-9 then 0, matching the keys.
    const auto abilities = game_data.value("abilities", nlohmann::json::object());
    const auto bound = game_data.value("hotbar", nlohmann::json::array());
    for (size_t index = 0; index < std::min<size_t>(bound.size(), 10); ++index) {
        if (!bound[index].is_string()) {
            spdlog::warn("Hotbar: entry {} is not an ability name.", index);
            continue;
        }
        const auto abilityName = bound[index].get<std::string>();
        auto* slot = m_document->GetElementById(fmt::format("hotbar-slot-{}", (index + 1) % 10));
        if (!slot || !abilities.contains(abilityName)) {
            spdlog::warn("Hotbar: can't bind '{}' to slot {}.", abilityName, (index + 1) % 10);
            continue;
        }
        const auto icon = abilities[abilityName].value("icon", "");
        slot->SetAttribute("sprite", icon);
        slot->SetAttribute("ability", abilityName);
        slot->SetAttribute("style", fmt::format("decorator: image({});", icon));
    }
}

bool ui_layer::handleHotbarKey(SDL_Scancode scancode, bool repeat)
{
    int digit = -1;
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
        digit = scancode - SDL_SCANCODE_1 + 1;
    else if (scancode == SDL_SCANCODE_0)
        digit = 0;
    if (digit < 0)
        return false;
    // Holding the key down must not cast again on every auto-repeat.
    if (repeat)
        return true;
    const auto* slot = m_document->GetElementById(fmt::format("hotbar-slot-{}", digit));
    if (!slot || !slot->HasAttribute("ability"))
        return true;
    const auto abilityName = slot->GetAttribute("ability")->Get<std::string>();
    if (!abilityName.empty())
        core::application::get().postMessage({ "game_layer", UseAbility { abilityName } });
    return true;
}

void ui_layer::showGameOver(const GameOver& over)
{
    auto* panel = m_document->GetElementById("game-over");
    if (!panel)
        return;
    if (auto* summary = m_document->GetElementById("game-over-summary"))
        summary->SetInnerRML(fmt::format("You survived {} turns, earning {} experience and {} copper.",
            over.turns, over.experience, over.copper));
    panel->SetAttribute("style", "display: block;");
    m_game_over_shown = true;
}

void ui_layer::onResize(int width, int height)
{
    const auto drawable = core::application::get().getFramebufferSize();
    const ViewportLayout layout({ width, height }, drawable);
    m_pointer_scale = layout.toDrawable({ 1.0f, 1.0f });
    m_render_interface->SetViewport(drawable.x, drawable.y);
    m_context->SetDimensions(Rml::Vector2i(drawable.x, drawable.y));
    m_context->SetDensityIndependentPixelRatio(m_pointer_scale.x);

    const auto map = layout.drawableMapSize();
    if (auto* main = m_document->QuerySelector(".main-section"))
        main->SetProperty("width", fmt::format("{}px", map.x));
    if (auto* bottom = m_document->QuerySelector(".bottom-panel"))
        bottom->SetProperty("height", fmt::format("{}px", drawable.y - map.y));
    if (auto* side = m_document->QuerySelector(".side-panel"))
        side->SetProperty("width", fmt::format("{}px", drawable.x - map.x));
}

void ui_layer::onRender()
{
    // Enable alpha blending for UI rendering.
    core::application::get().getGraphics().enableAlphaBlending(true);

    m_render_interface->BeginFrame();
    m_context->Render();
    m_render_interface->EndFrame();
}

ui_layer::~ui_layer()
{
    // Clear listeners first to avoid dangling pointers.
    m_hover_listeners.clear();

    if (m_document) {
        m_document->Close();
        m_document = nullptr;
    }

    if (m_rml_initialized) {
        Rml::Shutdown();
        m_rml_initialized = false;
    }

    m_render_interface.reset();
}
