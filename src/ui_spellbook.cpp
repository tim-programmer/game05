#include "ui_spellbook.h"

#include "core_util.h"

namespace ui {

    namespace {
        constexpr std::string spellbook_data_model_name{ "spellbook" };

        // Spell icon dimensions and layout constants.
        // These should match the CSS styles.
        constexpr int spell_icon_width{ 64 };
        constexpr int spell_icon_height{ 128 };
        constexpr int spell_icon_gap{ 8 };
        constexpr int spellbook_padding{ 16 };
    }

    void test_spell_activate(Rml::DataModelHandle, Rml::Event& id, const Rml::VariantList&)
    {
        spdlog::info("Spell activated! {}", static_cast<int>(id.GetId()));
    }

    spellbook::spellbook(Rml::Context* context)
    {
        auto data_model = context->CreateDataModel(spellbook_data_model_name);
        m_data_model_handle = data_model.GetModelHandle();

        // test spell list
        m_spells = {
            {"Fireball", "fireball-icon", "A ball of fire that deals damage."},
            {"Ice Lance", "icelance-icon", "A sharp lance of ice that pierces enemies."},
            {"Heal", "heal-icon", "Restores health to the target."},
            {"Lightning Bolt", "lightning-icon", "A bolt of lightning that strikes a single target."},
            {"Shield", "shield-icon", "Creates a protective shield that absorbs damage."},
            {"Summon Wolf", "wolf-icon", "Summons a wolf to fight alongside you."},
            {"Poison Cloud", "poison-icon", "A cloud of poison that damages enemies over time."},
            {"Teleport", "teleport-icon", "Instantly moves the caster to a target location."},
            {"Meteor", "meteor-icon", "Calls down a meteor that deals massive area damage."},
            {"Blessing", "blessing-icon", "Grants a temporary buff to allies."},

            {"Fireball2", "fireball-icon", "A ball of fire that deals damage."},
            {"Ice Lance2", "icelance-icon", "A sharp lance of ice that pierces enemies."},
            {"Heal2", "heal-icon", "Restores health to the target."},
            {"Lightning Bolt2", "lightning-icon", "A bolt of lightning that strikes a single target."},
            {"Shield2", "shield-icon", "Creates a protective shield that absorbs damage."},
            {"Summon Wolf2", "wolf-icon", "Summons a wolf to fight alongside you."},
            {"Poison Cloud2", "poison-icon", "A cloud of poison that damages enemies over time."},
            {"Teleport2", "teleport-icon", "Instantly moves the caster to a target location."},
            {"Meteor2", "meteor-icon", "Calls down a meteor that deals massive area damage."},
            {"Blessing2", "blessing-icon", "Grants a temporary buff to allies."},

            {"Fireball3", "fireball-icon", "A ball of fire that deals damage."},
            {"Ice Lance3", "icelance-icon", "A sharp lance of ice that pierces enemies."},
            {"Heal3", "heal-icon", "Restores health to the target."},
            {"Lightning Bolt3", "lightning-icon", "A bolt of lightning that strikes a single target."},
            {"Shield3", "shield-icon", "Creates a protective shield that absorbs damage."},
            {"Summon Wolf3", "wolf-icon", "Summons a wolf to fight alongside you."},
            {"Poison Cloud3", "poison-icon", "A cloud of poison that damages enemies over time."},
            {"Teleport3", "teleport-icon", "Instantly moves the caster to a target location."},
            {"Meteor3", "meteor-icon", "Calls down a meteor that deals massive area damage."},
            {"Blessing3", "blessing-icon", "Grants a temporary buff to allies."},
        };

        auto spell_handle = data_model.RegisterStruct<spell>();
        if(!spell_handle) {
            log_throw("Failed to register spell struct in spellbook data model");
        }
        spell_handle.RegisterMember("name", &spell::name);
        spell_handle.RegisterMember("icon", &spell::icon);
        spell_handle.RegisterMember("description", &spell::description);

        data_model.RegisterArray<std::vector<spell>>();

        data_model.BindEventCallback("spell_activate", test_spell_activate);

        data_model.Bind("visible_spells", &m_visible);
        data_model.Bind("page_index", &m_page_index);
        data_model.Bind("total_pages", &m_total_pages);
    }

    void spellbook::updateVisible()
    {
        if (!m_spellbook_element)
            log_throw("spellbook element is null");

        const int width = static_cast<int>(m_spellbook_element->GetClientWidth());
        const int height = static_cast<int>(m_spellbook_element->GetClientHeight());

        if (width <= 0 || height <= 0)
            return;

        if (width == m_last_width && height == m_last_height
            && m_page_index == m_last_page_index && m_spells.size() == m_last_spell_count)
            return;

        m_last_width = width;
        m_last_height = height;
        m_last_spell_count = m_spells.size();

        const int spells_per_row = (width - 2 * spellbook_padding) / (spell_icon_width + spell_icon_gap);
        const int spells_per_column = (height - 2 * spellbook_padding) / (spell_icon_height + spell_icon_gap);
        if (spells_per_row <= 0 || spells_per_column <= 0 || m_spells.empty()) {
            m_page_size = 0;
            m_total_pages = 0;
            m_page_index = 0;
            m_last_page_index = 0;
            m_visible.clear();
            m_data_model_handle.DirtyAllVariables();
            return;
        }

        m_page_size = spells_per_row * spells_per_column;
        m_total_pages = static_cast<int>((m_spells.size() + static_cast<size_t>(m_page_size) - 1) / static_cast<size_t>(m_page_size));
        m_page_index = std::clamp(m_page_index, 0, std::max(0, m_total_pages - 1));
        m_last_page_index = m_page_index;

        const size_t start = static_cast<size_t>(m_page_index) * static_cast<size_t>(m_page_size);
        const size_t end = std::min(start + static_cast<size_t>(m_page_size), m_spells.size());
        m_visible.assign(m_spells.begin() + static_cast<std::ptrdiff_t>(start),
            m_spells.begin() + static_cast<std::ptrdiff_t>(end));
        m_data_model_handle.DirtyAllVariables();
    }

    void spellbook::nextPage()
    {
        spdlog::warn("nextPage()");
        if (m_page_size > 0 && (m_page_index + 1) * m_page_size < static_cast<int>(m_spells.size())) {
            m_page_index++;
            updateVisible();
        }
    }

    void spellbook::prevPage()
    {
        spdlog::warn("prevPage()");
        if (m_page_index > 0) {
            m_page_index--;
            updateVisible();
        }
    }

    void spellbook::ProcessEvent(Rml::Event& event)
    {
        const Rml::String event_type = event.GetType();
        Rml::Element* current = event.GetCurrentElement();
        spdlog::debug("element: {}, event: {}", current->GetId(), event.GetType());
        if(current->GetId() == "sb-controls-prev" && event.GetId() == Rml::EventId::Click) {
            prevPage();
        } else if(current->GetId() == "sb-controls-next" && event.GetId() == Rml::EventId::Click) {
            nextPage();
        }
    }

    void spellbook::addAbility(const rl::ability& ability)
    {
        (void) ability;
        // if(!m_spellbook_element) {
        //     log_throw("spellbook element is null");
        // }

        // Rml::ElementPtr ability_element = Rml::Factory::InstanceElement(
        //     m_spellbook_element,
        //     "div",
        //     "ability-" + ability.name,
        //     Rml::XMLAttributes()
        // );

        // ability_element->SetInnerRML(
        //     "<div class='ability-name'>" + ability.name + "</div>"
        //     "<div class='ability-description'>" + ability.description + "</div>"
        //     "<div class='ability-cost'>Cost: " + std::to_string(ability.base_cost) + " " +
        //     (ability.cst_type == rl::cost_type::mana ? "Mana" :
        //      ability.cst_type == rl::cost_type::stamina ? "Stamina" :
        //      ability.cst_type == rl::cost_type::health ? "Health" : "None") +
        //     "</div>"
        // );

        // m_spellbook_element->AppendChild(std::move(ability_element));
    }
}