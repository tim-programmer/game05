#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "imgui_stdlib.h"

#include "tr/resource.h"
#include "core_util.h"

#include "application.h"
#include "debug_layer.h"

debug_layer::debug_layer(size_t max_messages, size_t max_messages_shown)
    : m_max_messages(max_messages)
    , m_max_shown(max_messages_shown)
    , m_ringbuffer_sink(std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(m_max_messages))
{
    m_ringbuffer_sink->set_level(spdlog::level::info);

    // N.B. the call to sinks() is not thread safe, so adding a new sink should only be done during
    // initialisation when we can reason about threads accessing the logger.
    spdlog::get("console")->sinks().emplace_back(m_ringbuffer_sink);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;   // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;    // Enable Gamepad Controls
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;     // Multiple view ports
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;       // Allow docking of imgui windows
#ifdef __EMSCRIPTEN__
    // For an Emscripten build we are disabling file-system access, so let's not attempt to do a fopen() of the imgui.ini file.
    // You may manually call LoadIniSettingsFromMemory() to load settings from your own storage.
    io.IniFilename = nullptr;
#endif // __EMSCRIPTEN__
    
    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    // When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
    ImGuiStyle& style = ImGui::GetStyle();
    if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImFontConfig font_cfg = ImFontConfig();
    font_cfg.FontDataOwnedByAtlas = false;

    auto font_data = tr::resource::load("fonts/roboto/Roboto-VariableFont_wdth,wght.ttf");
    m_debug_font = io.Fonts->AddFontFromMemoryTTF(font_data.data(), font_data.size(), 20.0f, &font_cfg);
    if(m_debug_font == nullptr) {
        log_throw("Invalid ImGui font");
    }

    font_data = tr::resource::load("fonts/0xProto/0xProtoNerdFont-Regular.ttf");
    m_console_font = io.Fonts->AddFontFromMemoryTTF(font_data.data(), font_data.size(), 16.0f, &font_cfg);
    if(m_console_font == nullptr) {
        log_throw("Invalid ImGui font");
    }

    // Setup Platform/Renderer backends
    //auto size = core::application::get().getFramebufferSize();
    auto& wnd = core::application::get().getWindow();
    ImGui_ImplSDL3_InitForOpenGL(wnd.getWindow(), wnd.getContext());
    ImGui_ImplOpenGL3_Init(wnd.glsl_version().c_str());
}

void debug_layer::onEvent(const core::event& evt)
{
    const SDL_Event* e = static_cast<SDL_Event*>(evt.getEvent());

    ImGui_ImplSDL3_ProcessEvent(e);

    if(e->type == SDL_EVENT_KEY_UP) {
        if(e->key.scancode == SDL_SCANCODE_GRAVE) {
            m_show = !m_show;
        }
    }
}

void debug_layer::onUpdate(double delta)
{
    (void) delta;
}

void debug_layer::onRender()
{
    if(m_show) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Debug Settings");
        ImGuiIO& io = ImGui::GetIO();
        // Render the FBO texture to an imgui window.
        //ImGui::Image(fbo.texture_id(), ImVec2(fbo.widthf(), fbo.heightf()), ImVec2(0.f, 1.f), ImVec2(1.f, 0.f));
        ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);
        static bool show_console = true;
        ImGui::Checkbox("Show Console", &show_console);
        ImGui::End();

        if(show_console) {
            if(ImGui::Begin("Console", &show_console)) {
                // XXX max messages to show etc. filter pattern?
                const char* const log_filters[] = { "Trace", "Debug", "Info", "Warn", "Error", "Critical", "Off" };
                const int level = m_ringbuffer_sink->level();
                static_assert(IM_ARRAYSIZE(log_filters) == spdlog::level::level_enum::n_levels);

                if(ImGui::BeginCombo("##LogLevel", log_filters[level], ImGuiComboFlags_None)) {
                    for(int n = 0; n < IM_ARRAYSIZE(log_filters); n++)
                    {
                        bool is_selected = (level == n); 
                        if(ImGui::Selectable(log_filters[n], is_selected)) {
                            m_ringbuffer_sink->set_level(spdlog::level::level_enum(n));
                        }
                        if(is_selected) {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::BeginChild("Log");
                ImGui::PushFont(m_console_font);
                std::vector<std::string> log_messages = m_ringbuffer_sink->last_formatted(m_max_shown);
                for(const auto& msg : log_messages) {
                    ImGui::Text("%s", msg.c_str());
                }
                // Magic to scroll to the bottom of the list, unless you have manually scrolled it to another position.
                if(m_scroll_to_bottom && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
                    ImGui::SetScrollHereY(1.0f);
                }
                ImGui::PopFont();
                ImGui::EndChild();
            }
            ImGui::End();
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Update and Render additional Platform Windows
        if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            auto& wnd = core::application::get().getWindow();
            SDL_Window* backup_current_window = wnd.getWindow();
            SDL_GLContext backup_current_context = wnd.getContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            // XXX replace with wnd.makeCurrent();
            SDL_GL_MakeCurrent(backup_current_window, backup_current_context);
        }
    }
}

debug_layer::~debug_layer()
{
    // //Clean up imgui
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}
