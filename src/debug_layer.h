#pragma once 

#include <vector>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/ringbuffer_sink.h>

#include "imgui.h"

#include "layer.h"

class debug_layer final : public core::layer 
{
public:
    explicit debug_layer(size_t max_messages = 1024, size_t max_messages_shown = 128);
    ~debug_layer();

    void onEvent(const core::event& evt);
    void onUpdate(double delta);
    void onRender();

    void setMaxShowMessages(size_t max_shown) noexcept { m_max_shown = max_shown; }
private:
    bool m_show{ false };
    size_t m_max_messages{ 1024 };
    size_t m_max_shown{ 128 };
    bool m_scroll_to_bottom{ true };
    std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> m_ringbuffer_sink;
    ImFont* m_console_font;
    ImFont* m_debug_font;
};