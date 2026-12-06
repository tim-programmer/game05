#pragma once

#include <memory>

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/Types.h>

#include "core_util.h"

class drag_listener : public Rml::EventListener
{
    std::string m_target_cls;
    std::string m_target_sprite;
    std::string m_target_ability;
    bool m_move{ false };
public:
    drag_listener() = default;
    ~drag_listener() override = default;

	/// Registers an elemenet as being a container of draggable elements.
	static void registerDraggableContainer(drag_listener* listener, Rml::Element* element, const std::string& target_class)
    {
        if(!element) {
            log_throw("Element to be registered as draggable was null.");
        }
        
        if(!listener) {
            log_throw("Listener to be registered as draggable was null.");
        }

        listener->m_target_cls = target_class;
        element->AddEventListener(Rml::EventId::Dragstart, listener);
        element->AddEventListener(Rml::EventId::Dragend, listener);
        element->AddEventListener(Rml::EventId::Dragdrop, listener);
    }

protected:
	void ProcessEvent(Rml::Event& event) override {
        spdlog::debug("drag_listener::ProcessEvent()");
        if (event == Rml::EventId::Dragstart) {
            spdlog::debug("drag start.");
            m_target_sprite.clear();
            m_target_ability.clear();
            m_move = false;
            Rml::Element* target_element = event.GetTargetElement();
            Rml::Element* current_element = event.GetCurrentElement();

            const auto hasSprite = [](Rml::Element* element) {
                return element && element->HasAttribute("sprite") && !element->GetAttribute("sprite")->Get<std::string>().empty();
            };
            if (hasSprite(target_element)) {
                m_target_sprite = target_element->GetAttribute("sprite")->Get<std::string>();
                // If we are dragging from hotbar then we want to actually move.
                if (target_element->IsClassSet(m_target_cls))
                    m_move = true;
            } else if (hasSprite(current_element)) {
                m_target_sprite = current_element->GetAttribute("sprite")->Get<std::string>();
                if (current_element->IsClassSet(m_target_cls))
                    m_move = true;
            } else {
                spdlog::warn("Drag from element without sprite ignored.");
            }
            Rml::Element* source = hasSprite(target_element) ? target_element : current_element;
            if (source && source->HasAttribute("ability"))
                m_target_ability = source->GetAttribute("ability")->Get<std::string>();
            if (!m_target_sprite.empty())
                spdlog::debug("Dragging sprite {} ({})", m_target_sprite, m_target_ability);
        } else if (event == Rml::EventId::Dragend) {
            spdlog::debug("drag end.");
            if (m_move) {
                Rml::Element* drag_element = static_cast<Rml::Element*>(event.GetParameter<void*>("drag_element", nullptr));
                if (drag_element && drag_element->IsClassSet(m_target_cls)) {
                    spdlog::debug("Remove sprite&style from id {}", drag_element->GetId());
                    drag_element->RemoveAttribute("sprite");
                    drag_element->RemoveAttribute("ability");
                    drag_element->SetAttribute("style", "decorator: none;");
                    m_target_sprite.clear();
                    m_move = false;
                }
            }
        } else if (event == Rml::EventId::Dragdrop) {
            Rml::Element* dest_element = event.GetTargetElement();
            Rml::Element* drag_element = static_cast<Rml::Element*>(event.GetParameter<void*>("drag_element", nullptr));
            if (!dest_element) {
                m_target_sprite.clear();
                m_move = false;
                return;
            }

            if (!dest_element->IsClassSet(m_target_cls)) {
                spdlog::debug("target element does not have class {} set", m_target_cls);

                if (m_move && drag_element) {
                    drag_element->RemoveAttribute("sprite");
                    drag_element->RemoveAttribute("ability");
                    drag_element->SetAttribute("style", "decorator: none;");
                }

                m_target_sprite.clear();
                m_move = false;
                return;
            }

            if (m_target_sprite.empty()) {
                spdlog::warn("Dragging sprite with no target set, logic bug?");
                return;
            }

            if (m_move && drag_element) {
                drag_element->RemoveAttribute("sprite");
                drag_element->RemoveAttribute("ability");
                drag_element->SetAttribute("style", "decorator: none;");
            }

            dest_element->SetAttribute("style", fmt::format("decorator: image({});", m_target_sprite));
            dest_element->SetAttribute("sprite", fmt::format("{}", m_target_sprite));
            if (m_target_ability.empty())
                dest_element->RemoveAttribute("ability");
            else
                dest_element->SetAttribute("ability", m_target_ability);
            m_target_sprite.clear();
            m_target_ability.clear();
            m_move = false;
        }
    }
};

using ui_drag_listener_ptr = std::unique_ptr<drag_listener>;