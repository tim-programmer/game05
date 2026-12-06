#pragma once

#include <vector>
#include <string>

#include <RmlUi/Core.h>
#include <RmlUi/Core/Types.h>

#include "abilities.h"

namespace ui {

    class spellbook : public Rml::EventListener
    {
    public:
        struct spell
        {
            std::string name;
            std::string icon;
            std::string description;
        };
        spellbook(Rml::Context* context, std::vector<spell> spells);
        ~spellbook() = default;

        void addAbility(const rl::ability& ability);

        void setSpellbookElement(Rml::Element* spellbook_element) {
            m_spellbook_element = spellbook_element;
        }
        void nextPage();
        void prevPage();
        void updateVisible();

        void setPopup(Rml::ElementDocument* document, const std::string& popup_cls);
        void ProcessEvent(Rml::Event& event);
    private:
        void ShowPopup();
        void HidePopup();
        
        Rml::Element* m_spellbook_element{ nullptr };
        Rml::DataModelHandle m_data_model_handle;
        std::vector<spell> m_spells;
        std::vector<spell> m_visible;
        int m_page_index{ 0 };
        int m_page_size{ 0 };
        int m_total_pages{ 0 };
        int m_last_width{ -1 };
        int m_last_height{ -1 };
        int m_last_page_index{ -1 };
        size_t m_last_spell_count{ 0 };
};

} // namespace ui