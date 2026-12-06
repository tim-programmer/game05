#pragma once

#include <any>
#include <deque>
#include <string>
#include <concepts>
#include <memory>
#include <type_traits>
#include <vector>

#include <glm/glm.hpp>

#include "tr/tr_window.h"
#include "tr/tr_graphics_api.h"
#include "layer.h"

namespace core {

    struct application_info
    {
        virtual ~application_info() {}
        std::string m_name{ "core application" };
        int m_width{ 1920 };
        int m_height{ 1080 };
        bool m_fullscreen{ true };
        int m_verbosity{ 0 };
        std::string m_graphics_resources{ "graphics.cfg" };
    };

    struct app_message 
    {
        std::string m_layer;
        std::any m_message;
    };

    class application final
    {
    public:
        using iterator = layer_list::iterator;
        using const_iterator = layer_list::const_iterator;

        application(const application_info& info = {});
        ~application();

        static application& get() { return *application::m_instance; }

        void run();
        void stop() noexcept;
        double getTime() const;
        glm::ivec2 getWindowSize() const;
        glm::ivec2 getFramebufferSize() const;

        enum MouseButtonFlags {
            mbLeft = 1,
            mbMiddle = 2,
            mbRight = 4
        };
        MouseButtonFlags getMouseState(float& x, float& y) const;

        template<typename T, typename... Args>
        requires(std::is_base_of_v<core::layer, T>)
        void pushLayer(Args&&... args)
        {
            m_layers.emplace_back(std::make_unique<T>(std::forward<Args>(args)...));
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
        constexpr const layer& front() const noexcept { return *m_layers.front(); }
        constexpr const layer& back() const noexcept { return *m_layers.back(); }

        tr::window_object& getWindow() noexcept { return m_main_window; }
        tr::graphics_api& getGraphics() noexcept { return m_graphics; }

        /// Queue a message for a layer. Single-threaded: call from the main loop only.
        void postMessage(const app_message& msg);
        /// Remove and return every queued message for a layer, oldest first.
        std::vector<app_message> takeMessages(const std::string& layer);

    private:
        void initialize(const application_info& info);
        void terminate();

        layer_list m_layers;
        bool m_running{ false };
        tr::window_object m_main_window;
        tr::graphics_api m_graphics;
        std::deque<app_message> m_message_queue;
        static inline application* m_instance{ nullptr };
    };

}
