#include <string>
#include <memory>
#include <type_traits>
#include <vector>

#include "events.h"

namespace core {

    class application_layer
    {
    public:
        virtual ~application_layer() = default;

        virtual void on_event(event& evt) {}
        virtual void on_update(float delta) {}
        virtual void on_render() {}
    };

    using application_layer_ptr = std::unique_ptr<application_layer>;
    using application_layer_list = std::vector<application_layer_ptr>;

    struct application_info {
        virtual ~application_info() {}
        std::string m_name{ "core application" };
        int m_width{ 1920 };
        int m_height{ 1080 };
    };

    class application {
    public:
        using iterator = application_layer_list::iterator;
        using const_iterator = application_layer_list::const_iterator;

        application(const application_info& info = {});
        ~application();

        template<typename T>
        requires(std::is_base_of_v<application_layer, T>)
        void push_layer()
        {
            m_layers.emplace_back(std::make_unique<T>());
        }

        template<typename... Args> constexpr void emplace_back(Args&&... args) { m_layers.emplace_back(std::forward<Args>(args)...); }
        constexpr bool empty() const noexcept { return m_layers.empty(); }
        constexpr iterator begin() noexcept { return m_layers.begin(); }
        constexpr iterator end() noexcept { return m_layers.end(); }
        constexpr const_iterator begin() const noexcept { return m_layers.begin(); }
        constexpr const_iterator end() const noexcept { return m_layers.end(); }
        constexpr const_iterator cbegin() const noexcept { return m_layers.cbegin(); }
        constexpr const_iterator cend() const noexcept { return m_layers.cend(); }
        constexpr std::size_t size() const noexcept { return m_layers.size(); }
        constexpr const application_layer& front() const noexcept { return *m_layers.front(); }
        constexpr const application_layer& back() const noexcept { return *m_layers.back(); }

        void run();

    private:
        void initialize();
        bool update(float t);
        void render();
        void terminate();

        application_info m_info;
        application_layer_list m_layers;
    };

}
