#include <deque>
#include <fstream>
#include <string>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <assimp/Importer.hpp>      // C++ importer interface
#include <assimp/scene.h>           // Output data structure
#include <assimp/postprocess.h>     // Post processing flags

#include <flecs.h>

#include <glad/gl.h>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "imgui_stdlib.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/version.h>     // __EMSCRIPTEN_major__ etc.
#include <emscripten/emscripten_mainloop_stub.h>
#endif

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <argparse/argparse.hpp>

#include "resource.h"
#include "tr_camera.h"
#include "tr_color.h"
#include "tr_pipeline_factory.h"
#include "tr_font.h"
#include "tr_render.h"
#include "ez_texture_render.h"

#include "rng.h"

#include "file_notifier.h"

#include "rl/rl_map.h"

#include "ui/skia_instance.h"
#include "ui/user_interface.h"
#include "map_render.h"


void CheckGLError(const char* function)
{
    GLenum err;
    while((err = glGetError()) != GL_NO_ERROR) {
        std::cerr << "OpenGL Error in " << function << ": " << err << std::endl;
    }
}

GLuint VAO, VBO, EBO;

struct vertex1
{
    glm::vec3 pos;
    uint8_t color[4];
    glm::vec3 normal;
};

struct vertex2
{
    glm::vec2 tex0;
    glm::vec2 tex1;
};

struct basic_vertex
{
    glm::vec3 pos;
    glm::vec3 color;
    //uint8_t color[4];
    glm::vec2 tex0;
};


void load_scene_file(std::string_view scene_file)
{
    Assimp::Importer importer;

    // And have it read the given file with some example postprocessing
    // Usually - if speed is not the most important aspect for you - you'll
    // probably to request more postprocessing than we do in this example.
    const aiScene* scene = importer.ReadFile(std::string(scene_file),
        aiProcess_Triangulate            |
        aiProcess_JoinIdenticalVertices  |
        aiProcess_SortByPType);
    (void) scene;
}

void init_imgui(tr::window_object& wnd)
{
    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;   // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;    // Enable Gamepad Controls
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;     // Multiple view ports
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;       // Allow docking of imgui windows
    
    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    // When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
    ImGuiStyle& style = ImGui::GetStyle();
    if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    // Setup Platform/Renderer backends
    ImGui_ImplSDL3_InitForOpenGL(wnd.window(), wnd.context());
    ImGui_ImplOpenGL3_Init(wnd.glsl_version().c_str());

    // Load Fonts
    // - If no fonts are loaded, dear imgui will use the default font. You can also load multiple fonts and use ImGui::PushFont()/PopFont() to select them.
    // - AddFontFromFileTTF() will return the ImFont* so you can store it if you need to select the font among multiple.
    // - If the file cannot be loaded, the function will return a nullptr. Please handle those errors in your application (e.g. use an assertion, or display an error and quit).
    // - The fonts will be rasterized at a given size (w/ oversampling) and stored into a texture when calling ImFontAtlas::Build()/GetTexDataAsXXXX(), which ImGui_ImplXXXX_NewFrame below will call.
    // - Use '#define IMGUI_ENABLE_FREETYPE' in your imconfig file to use Freetype for higher quality font rendering.
    // - Read 'docs/FONTS.md' for more instructions and details.
    // - Remember that in C/C++ if you want to include a backslash \ in a string literal you need to write a double backslash \\ !
    // - Our Emscripten build process allows embedding fonts to be accessible at runtime from the "fonts/" folder. See Makefile.emscripten for details.
    //io.Fonts->AddFontDefault();
    //io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf", 18.0f);
    //io.Fonts->AddFontFromFileTTF("../../misc/fonts/DroidSans.ttf", 16.0f);
    // auto font_data = tr::resource::load("fonts/roboto/Roboto-VariableFont_wdth,wght.ttf");
    // ImFont* font = io.Fonts->AddFontFromMemoryTTF(font_data.data(), font_data.size(), 20.0f);
    //io.Fonts->AddFontFromFileTTF("../../misc/fonts/Cousine-Regular.ttf", 15.0f);
    //ImFont* font = io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\ArialUni.ttf", 18.0f, nullptr, io.Fonts->GetGlyphRangesJapanese());
    // IM_ASSERT(font != nullptr);
}

// Helper to display a little (?) mark which shows a tooltip when hovered.
// In your own code you may want to display an actual icon if you are using a merged icon fonts (see docs/FONTS.md)
static void HelpMarker(const char* desc)
{
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip())
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(desc);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

static void ShowDockingDisabledMessage()
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui::Text("ERROR: Docking is not enabled! See Demo > Configuration.");
    ImGui::Text("Set io.ConfigFlags |= ImGuiConfigFlags_DockingEnable in your code, or ");
    ImGui::SameLine(0.0f, 0.0f);
    if (ImGui::SmallButton("click here"))
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
}

// void ShowExampleAppDockSpace(bool* p_open)
// {
//     // Variables to configure the Dockspace example.
//     static bool opt_fullscreen = true; // Is the Dockspace full-screen?
//     static bool opt_padding = false; // Is there padding (a blank space) between the window edge and the Dockspace?
//     static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None; // Config flags for the Dockspace

//     // In this example, we're embedding the Dockspace into an invisible parent window to make it more configurable.
//     // We set ImGuiWindowFlags_NoDocking to make sure the parent isn't dockable into because this is handled by the Dockspace.
//     //
//     // ImGuiWindowFlags_MenuBar is to show a menu bar with config options. This isn't necessary to the functionality of a
//     // Dockspace, but it is here to provide a way to change the configuration flags interactively.
//     // You can remove the MenuBar flag if you don't want it in your app, but also remember to remove the code which actually
//     // renders the menu bar, found at the end of this function.
//     ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;

//     // Is the example in Fullscreen mode?
//     if (opt_fullscreen)
//     {
//         // If so, get the main viewport:
//         const ImGuiViewport* viewport = ImGui::GetMainViewport();

//         // Set the parent window's position, size, and viewport to match that of the main viewport. This is so the parent window
//         // completely covers the main viewport, giving it a "full-screen" feel.
//         ImGui::SetNextWindowPos(viewport->WorkPos);
//         ImGui::SetNextWindowSize(viewport->WorkSize);
//         ImGui::SetNextWindowViewport(viewport->ID);

//         // Set the parent window's styles to match that of the main viewport:
//         ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f); // No corner rounding on the window
//         ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f); // No border around the window

//         // Manipulate the window flags to make it inaccessible to the user (no titlebar, resize/move, or navigation)
//         window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
//         window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
//     }
//     else
//     {
//         // The example is not in Fullscreen mode (the parent window can be dragged around and resized), disable the
//         // ImGuiDockNodeFlags_PassthruCentralNode flag.
//         dockspace_flags &= ~ImGuiDockNodeFlags_PassthruCentralNode;
//     }

//     // When using ImGuiDockNodeFlags_PassthruCentralNode, DockSpace() will render our background
//     // and handle the pass-thru hole, so the parent window should not have its own background:
//     if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
//         window_flags |= ImGuiWindowFlags_NoBackground;

//     // If the padding option is disabled, set the parent window's padding size to 0 to effectively hide said padding.
//     if (!opt_padding)
//         ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

//     // Important: note that we proceed even if Begin() returns false (aka window is collapsed).
//     // This is because we want to keep our DockSpace() active. If a DockSpace() is inactive,
//     // all active windows docked into it will lose their parent and become undocked.
//     // We cannot preserve the docking relationship between an active window and an inactive docking, otherwise
//     // any change of dockspace/settings would lead to windows being stuck in limbo and never being visible.
//     ImGui::Begin("DockSpace Demo", p_open, window_flags);

//     // Remove the padding configuration - we pushed it, now we pop it:
//     if (!opt_padding)
//         ImGui::PopStyleVar();

//     // Pop the two style rules set in Fullscreen mode - the corner rounding and the border size.
//     if (opt_fullscreen)
//         ImGui::PopStyleVar(2);

//     // Check if Docking is enabled:
//     ImGuiIO& io = ImGui::GetIO();
//     if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)
//     {
//         // If it is, draw the Dockspace with the DockSpace() function.
//         // The GetID() function is to give a unique identifier to the Dockspace - here, it's "MyDockSpace".
//         ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
//         ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);
//     }
//     else
//     {
//         // Docking is DISABLED - Show a warning message
//         ShowDockingDisabledMessage();
//     }

//     // This is to show the menu bar that will change the config settings at runtime.
//     // If you copied this demo function into your own code and removed ImGuiWindowFlags_MenuBar at the top of the function,
//     // you should remove the below if-statement as well.
//     if (ImGui::BeginMenuBar())
//     {
//         if (ImGui::BeginMenu("Options"))
//         {
//             // Disabling fullscreen would allow the window to be moved to the front of other windows,
//             // which we can't undo at the moment without finer window depth/z control.
//             ImGui::MenuItem("Fullscreen", NULL, &opt_fullscreen);
//             ImGui::MenuItem("Padding", NULL, &opt_padding);
//             ImGui::Separator();

//             // Display a menu item for each Dockspace flag, clicking on one will toggle its assigned flag.
//             if (ImGui::MenuItem("Flag: NoSplit",                "", (dockspace_flags & ImGuiDockNodeFlags_NoSplit) != 0))                 { dockspace_flags ^= ImGuiDockNodeFlags_NoSplit; }
//             if (ImGui::MenuItem("Flag: NoResize",               "", (dockspace_flags & ImGuiDockNodeFlags_NoResize) != 0))                { dockspace_flags ^= ImGuiDockNodeFlags_NoResize; }
//             if (ImGui::MenuItem("Flag: NoDockingInCentralNode", "", (dockspace_flags & ImGuiDockNodeFlags_NoDockingInCentralNode) != 0))  { dockspace_flags ^= ImGuiDockNodeFlags_NoDockingInCentralNode; }
//             if (ImGui::MenuItem("Flag: AutoHideTabBar",         "", (dockspace_flags & ImGuiDockNodeFlags_AutoHideTabBar) != 0))          { dockspace_flags ^= ImGuiDockNodeFlags_AutoHideTabBar; }
//             if (ImGui::MenuItem("Flag: PassthruCentralNode",    "", (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode) != 0, opt_fullscreen)) { dockspace_flags ^= ImGuiDockNodeFlags_PassthruCentralNode; }
//             ImGui::Separator();

//             // Display a menu item to close this example.
//             if (ImGui::MenuItem("Close", NULL, false, p_open != NULL))
//                 if (p_open != NULL) // Remove MSVC warning C6011 (NULL dereference) - the `p_open != NULL` in MenuItem() does prevent NULL derefs, but IntelliSense doesn't analyze that deep so we need to add this in ourselves.
//                     *p_open = false; // Changing this variable to false will close the parent window, therefore closing the Dockspace as well.
//             ImGui::EndMenu();
//         }

//         // Show a help marker that gives an overview of what this example is and does.
//         HelpMarker(
//             "When docking is enabled, you can ALWAYS dock MOST window into another! Try it now!" "\n"
//             "- Drag from window title bar or their tab to dock/undock." "\n"
//             "- Drag from window menu button (upper-left button) to undock an entire node (all windows)." "\n"
//             "- Hold SHIFT to disable docking." "\n"
//             "This demo app has nothing to do with it!" "\n\n"
//             "This demo app only demonstrates the use of ImGui::DockSpace() which allows you to manually create a docking node _within_ another window." "\n\n"
//             "Read comments in ShowExampleAppDockSpace() for more details.");

//         ImGui::EndMenuBar();
//     }

//     // End the parent window that contains the Dockspace:
//     ImGui::End();
// }

void ShowExampleAppDockSpace(bool* p_open, bool resize)
{
    // READ THIS !!!
    // TL;DR; this demo is more complicated than what most users you would normally use.
    // If we remove all options we are showcasing, this demo would become:
    //     void ShowExampleAppDockSpace()
    //     {
    //         ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());
    //     }
    // In most cases you should be able to just call DockSpaceOverViewport() and ignore all the code below!
    // In this specific demo, we are not using DockSpaceOverViewport() because:
    // - (1) we allow the host window to be floating/moveable instead of filling the viewport (when opt_fullscreen == false)
    // - (2) we allow the host window to have padding (when opt_padding == true)
    // - (3) we expose many flags and need a way to have them visible.
    // - (4) we have a local menu bar in the host window (vs. you could use BeginMainMenuBar() + DockSpaceOverViewport()
    //      in your code, but we don't here because we allow the window to be floating)

    static bool opt_fullscreen = true;
    static bool opt_padding = false;
    static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;

    // We are using the ImGuiWindowFlags_NoDocking flag to make the parent window not dockable into,
    // because it would be confusing to have two docking targets within each others.
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    if(opt_fullscreen) {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
        window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
    } else {
        dockspace_flags &= ~ImGuiDockNodeFlags_PassthruCentralNode;
    }

    // When using ImGuiDockNodeFlags_PassthruCentralNode, DockSpace() will render our background
    // and handle the pass-thru hole, so we ask Begin() to not render a background.
    if(dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode) {
        window_flags |= ImGuiWindowFlags_NoBackground;
    }

    // Important: note that we proceed even if Begin() returns false (aka window is collapsed).
    // This is because we want to keep our DockSpace() active. If a DockSpace() is inactive,
    // all active windows docked into it will lose their parent and become undocked.
    // We cannot preserve the docking relationship between an active window and an inactive docking, otherwise
    // any change of dockspace/settings would lead to windows being stuck in limbo and never being visible.
    if(!opt_padding) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    }
    ImGui::Begin("DockSpace Demo", p_open, window_flags);
    if(!opt_padding) {
        ImGui::PopStyleVar();
    }

    if(opt_fullscreen) {
        ImGui::PopStyleVar(2);
    }

    // Submit the DockSpace
    ImGuiIO& io = ImGui::GetIO();
    if(io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
        ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);
    } else {
        ShowDockingDisabledMessage();
    }

    if(ImGui::BeginMenuBar()) {
        if(ImGui::BeginMenu("Options")) {
            // Disabling fullscreen would allow the window to be moved to the front of other windows,
            // which we can't undo at the moment without finer window depth/z control.
            ImGui::MenuItem("Fullscreen", NULL, &opt_fullscreen);
            ImGui::MenuItem("Padding", NULL, &opt_padding);
            ImGui::Separator();

            if(ImGui::MenuItem("Flag: NoDockingOverCentralNode", "", (dockspace_flags & ImGuiDockNodeFlags_NoDockingOverCentralNode) != 0)) { dockspace_flags ^= ImGuiDockNodeFlags_NoDockingOverCentralNode; }
            if(ImGui::MenuItem("Flag: NoDockingSplit",         "", (dockspace_flags & ImGuiDockNodeFlags_NoDockingSplit) != 0))             { dockspace_flags ^= ImGuiDockNodeFlags_NoDockingSplit; }
            if(ImGui::MenuItem("Flag: NoUndocking",            "", (dockspace_flags & ImGuiDockNodeFlags_NoUndocking) != 0))                { dockspace_flags ^= ImGuiDockNodeFlags_NoUndocking; }
            if(ImGui::MenuItem("Flag: NoResize",               "", (dockspace_flags & ImGuiDockNodeFlags_NoResize) != 0))                   { dockspace_flags ^= ImGuiDockNodeFlags_NoResize; }
            if(ImGui::MenuItem("Flag: AutoHideTabBar",         "", (dockspace_flags & ImGuiDockNodeFlags_AutoHideTabBar) != 0))             { dockspace_flags ^= ImGuiDockNodeFlags_AutoHideTabBar; }
            if(ImGui::MenuItem("Flag: PassthruCentralNode",    "", (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode) != 0, opt_fullscreen)) { dockspace_flags ^= ImGuiDockNodeFlags_PassthruCentralNode; }
            ImGui::Separator();

            if (ImGui::MenuItem("Close", NULL, false, p_open != NULL))
                *p_open = false;
            ImGui::EndMenu();
        }
        HelpMarker(
            "When docking is enabled, you can ALWAYS dock MOST window into another! Try it now!" "\n"
            "- Drag from window title bar or their tab to dock/undock." "\n"
            "- Drag from window menu button (upper-left button) to undock an entire node (all windows)." "\n"
            "- Hold SHIFT to disable docking (if io.ConfigDockingWithShift == false, default)" "\n"
            "- Hold SHIFT to enable docking (if io.ConfigDockingWithShift == true)" "\n"
            "This demo app has nothing to do with enabling docking!" "\n\n"
            "This demo app only demonstrate the use of ImGui::DockSpace() which allows you to manually create a docking node _within_ another window." "\n\n"
            "Read comments in ShowExampleAppDockSpace() for more details.");

        ImGui::EndMenuBar();
    }

    static bool is_init = true;
    if(is_init || resize) {
        is_init = false;
        ImGuiID parent_node = ImGui::DockBuilderAddNode();
        ImGui::DockBuilderSetNodePos(parent_node, ImGui::GetWindowPos());
        ImGui::DockBuilderSetNodeSize(parent_node, ImGui::GetWindowSize());

        ImGuiID settings_node = ImGui::DockBuilderAddNode();
        ImGuiID main_node = ImGui::DockBuilderAddNode();

        ImGuiID node_test;
        ImGuiID node_settings;
        ImGuiID node_game;
        ImGuiID node_controls;
        
        ImGui::DockBuilderSplitNode(parent_node, ImGuiDir_Left, 0.2f, &settings_node, &main_node);
        ImGui::DockBuilderSplitNode(settings_node, ImGuiDir_Up, 0.5f, &node_settings, &node_test);
        ImGui::DockBuilderSplitNode(main_node, ImGuiDir_Down, 0.2f, &node_controls, &node_game);

        ImGui::DockBuilderDockWindow("Settings", node_settings);
        ImGui::DockBuilderDockWindow("Test", node_test);
        ImGui::DockBuilderDockWindow("Game", node_game);
        ImGui::DockBuilderDockWindow("Controls", node_controls);

        ImGui::DockBuilderFinish(parent_node);
    }

    ImGui::End();
}

#include <filesystem>

struct position {
    float x, y;
};
 
struct velocity {
    float x, y;
};

struct health {
    int hp;
    int max_hp;
};

struct drawable {
};

#include <thread>
using namespace std::chrono_literals;

// class application
// {
// public:
//     application(int argc, char* argv[]) 
//     {

//     }
//     void update() 
//     {
//         try {

//         } catch(std::runtime_error e) {
//             spdlog::critical("Rune error: {}", e.what());
//             std::exit(1);
//         }
//     }
//     void terminate()
//     {

//     }
// private:
//     bool windowed_{ false };
//     size_t width_{ 1440 };
//     size_t height_{ 960 };
//     int verbosity_{ 0 };
//     std::string resource_path_{ };
//     // XXX
// };

struct sprite_pt
{
    glm::vec2 pos;
    glm::vec2 tex;
};


struct sprite_inst
{
    glm::mat4 model;
    glm::u8vec4 color;
    glm::vec4 tex_coord;
};

// class sprite_batcher
// {
// public:
//     sprite_batcher(tr::pipeline_factory& graphics_engine)
//         : m_vto(graphics_engine.create_vertex_object())
//     {
//         tr::vertex_format_list_t sprite_vtx_fmt{
//             // attribute 0 is the position
//             tr::vertex_format{ "sb:sprite_pt:pos", 0, 2, tr::data_format::FLOAT32, offsetof(sprite_pt, pos) },
//             // attribute 1 is the texture co-ordinates.
//             tr::vertex_format{ "sb:sprite_pt:tex", 1, 2, tr::data_format::FLOAT32, offsetof(sprite_pt, tex) },
//         };
//         // these are per-instance variables.
//         tr::vertex_format_list_t sprite_model_fmt{
//             // attribute 2 is the instance model
//             tr::vertex_format{ "sb:sprite_inst:model", 2, 1, tr::data_format::MAT4, offsetof(sprite_inst, model) },
//             // atribute 3 is per instance color
//             tr::vertex_format{ "sb:sprite_inst:color", 6, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(sprite_inst, color) },
//         };
//         sprite_model_fmt[0].m_divisor = 1;
//         sprite_model_fmt[1].m_divisor = 1;

//         m_vto.add<sprite_pt>(sprite_vtx_fmt);
//         m_vto.add<sprite_inst>(sprite_model_fmt);
//         m_vto.build(true, tr::data_format::UINT16);

//         // 0         1
//         // +---------+
//         // |        /|
//         // |       / |
//         // |      /  |
//         // |     /   |
//         // |    /    |
//         // |   /     |
//         // |  /      |
//         // | /       |
//         // |/        |
//         // +---------+
//         // 3         2
//         std::vector<uint8_t> indices{ 
//             0, 1, 3,
//             1, 2, 3,
//         };
//         m_vto.update(indices);
//     }
    
//     void push(float pw, float ph, const rect<float>& tc, const glm::mat4& model, const glm::u8vec4& color)
//     {
//         const float px{ 0 };
//         const float py{ 0 };
//         m_data.emplace_back(glm::vec2(px,      py     ), glm::vec2(tc.left(),  1.0f - tc.top()));
//         m_data.emplace_back(glm::vec2(px,      py + ph), glm::vec2(tc.left(),  1.0f - tc.bottom()));
//         m_data.emplace_back(glm::vec2(px + pw, py + ph), glm::vec2(tc.right(), 1.0f - tc.bottom()));
//         m_data.emplace_back(glm::vec2(px + pw, py     ), glm::vec2(tc.right(), 1.0f - tc.top()));

//         m_instance_data.emplace_back(model, color);
        
//         ++m_instance_count;
//     }

//     void begin()
//     {
//         m_data.clear();
//         m_instance_data.clear();
//         m_instance_count = 0;
//     }

//     void render(tr::shader_object& shader, tr::texture_object_ptr tex)
//     {
//         // update vertices
//         m_vto.update(0, m_data);
//         m_vto.update(1, m_instance_data);

//         shader.apply();
//         m_vto.bind();
//         tex->bind();
//         m_vto.draw(m_instance_count);
//     }
// private:
//     tr::vertex_object m_vto;
//     std::vector<sprite_pt> m_data;
//     std::vector<sprite_inst> m_instance_data;
//     size_t m_instance_count{ 0 };
// };

// sprite batcher mk.1, instancing with texture co-ordinate.
class sprite_batcher_instanced
{
public:
    sprite_batcher_instanced(tr::pipeline_factory& graphics_engine, tr::texture_object_ptr texptr, float img_w, float img_h)
        : m_vto(graphics_engine.create_vertex_object())
        , m_tex(texptr)
    {
        tr::vertex_format_list_t sprite_vtx_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "sb:sprite_pt:pos", 0, 2, tr::data_format::FLOAT32, offsetof(sprite_pt, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "sb:sprite_pt:tex", 1, 2, tr::data_format::FLOAT32, offsetof(sprite_pt, tex) },
        };
        // these are per-instance variables.
        tr::vertex_format_list_t sprite_model_fmt{
            // attribute 2 is the instance model
            tr::vertex_format{ "sb:sprite_inst:model", 2, 1, tr::data_format::MAT4, offsetof(sprite_inst, model) },
            // atribute 3 is per instance color
            tr::vertex_format{ "sb:sprite_inst:color", 6, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(sprite_inst, color) },
            tr::vertex_format{ "sb:sprite_inst:tex",   7, 4, tr::data_format::FLOAT32, offsetof(sprite_inst, tex_coord) },
        };
        sprite_model_fmt[0].m_divisor = 1;
        sprite_model_fmt[1].m_divisor = 1;
        sprite_model_fmt[2].m_divisor = 1;

        m_vto.add<sprite_pt>(sprite_vtx_fmt);
        m_vto.add<sprite_inst>(sprite_model_fmt);
        m_vto.build(true, tr::data_format::UINT16);

        // 2         3
        // +---------+
        // |        /|
        // |       / |
        // |      /  |
        // |     /   |
        // |    /    |
        // |   /     |
        // |  /      |
        // | /       |
        // |/        |
        // +---------+
        // 0         1
        std::vector<uint16_t> indices{ 
            0, 1, 2,
            2, 3, 0,
        };
        m_vto.update(indices);

        std::vector<sprite_pt> a_pos_tex;
        const float tw = img_w / 2.0f;
        const float th = img_h / 2.0f;
        a_pos_tex.emplace_back(glm::vec2(-tw, -th), glm::vec2(0.0f, 1.0f));
        a_pos_tex.emplace_back(glm::vec2(-tw,  th), glm::vec2(0.0f, 0.0f));
        a_pos_tex.emplace_back(glm::vec2( tw,  th), glm::vec2(1.0f, 0.0f));
        a_pos_tex.emplace_back(glm::vec2( tw, -th), glm::vec2(1.0f, 1.0f));

        m_vto.update(0, a_pos_tex);
    }
    
    void push(const glm::mat4& model, const glm::u8vec4& color, const glm::vec4& instance_tex_coord)
    {
        m_instance_data.emplace_back(model, color, instance_tex_coord);
        ++m_instance_count;
    }

    void begin()
    {
        //m_data.clear();
        m_instance_data.clear();
        m_instance_count = 0;
    }

    void render(tr::shader_object& shader)
    {
        // update vertices
        //m_vto.update(0, m_data);
        m_vto.update(1, m_instance_data);

        shader.apply();
        m_vto.bind();
        m_tex->bind();
        m_vto.draw(m_instance_count);
    }
private:
    tr::vertex_object m_vto;
    tr::texture_object_ptr m_tex;
    std::vector<sprite_inst> m_instance_data;
    size_t m_instance_count{ 0 };
};

// sprite batcher mk.2, rendering triangles in a big vbo
// class sprite_batcher
// {
// public:
//     sprite_batcher(tr::pipeline_factory& graphics_engine, tr::texture_object_ptr texptr)
//         : m_vto(graphics_engine.create_vertex_object())
//         , m_tex(texptr)
//     {
//         tr::vertex_format_list_t sprite_vtx_fmt{
//             // attribute 0 is the position
//             tr::vertex_format{ "sb:sprite_ptc:pos", 0, 2, tr::data_format::FLOAT32, offsetof(sprite_ptc, pos) },
//             // attribute 1 is the texture co-ordinates.
//             tr::vertex_format{ "sb:sprite_ptc:tex", 1, 2, tr::data_format::FLOAT32, offsetof(sprite_ptc, tex) },
//             tr::vertex_format{ "sb:sprite_ptc:col", 2, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(sprite_ptc, col) },
//         };
//         m_vto.add<sprite_ptc>(sprite_vtx_fmt);
//         // not indexed.
//         m_vto.build(false);
//     }
//     void push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const glm::u8vec4& color)
//     {
//         m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x       , tc.y + tc.w), color);
//         m_data.emplace_back(glm::vec2(pos.x        , pos.y + dim.y), glm::vec2(tc.x       , tc.y       ), color);
//         m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.x + tc.z, tc.y       ), color);

//         m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.x + tc.z, tc.y       ), color);
//         m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y        ), glm::vec2(tc.x + tc.z, tc.y + tc.w), color);
//         m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x       , tc.y + tc.w), color);
//     }
//     void begin()
//     {
//         m_data.clear();
//     }
//     void render(tr::shader_object& shader)
//     {
//         m_vto.update(0, m_data);
//         shader.apply();
//         m_vto.bind();
//         m_tex->bind();
//         m_vto.draw();
//     }
// private:
//     tr::vertex_object m_vto;
//     tr::texture_object_ptr m_tex;
//     std::vector<sprite_ptc> m_data;
// };

// class sprite
// {
// public:
//     explicit sprite(const point<int>& pos, const rect<int>& r, size_t tw, size_t th)
//         : m_dim{ static_cast<float>(r.width()), static_cast<float>(r.height()) }
//         , m_half_dim{ static_cast<float>(r.width()) / 2.0f, static_cast<float>(r.height()) / 2.0f }
//         , m_pos(pos.x<float>(), pos.y<float>())
//     {
//         const float wscale = 1.0f / static_cast<float>(tw);
//         const float hscale = 1.0f / static_cast<float>(th);

//         m_tc = glm::vec4(
//             r.left<float>() * wscale,
//             r.top<float>() * hscale,
//             static_cast<float>(r.left() + r.width()  - 1) * wscale,
//             static_cast<float>(r.top()  + r.height() - 1) * hscale
//         );
//     }

//     virtual ~sprite()
//     {
//     }

//     virtual void draw(tr::sprite_batcher_2d& batch)
//     {
//         if(m_model_dirty) {
//             m_model_dirty = false;

//             m_model = glm::scale(glm::mat4{ 1.f }, m_scale);
//             m_model = glm::translate(m_model, glm::vec3(m_half_dim.x() + m_pos.x(), m_half_dim.y() + m_pos.y(), 0));
//             m_model = glm::rotate(m_model, m_rotation, glm::vec3(0, 0, 1.0f));
//         }

//         //batch.push(m_model, m_sprite_color, m_tc);
//         batch.push(glm::vec2{ m_pos.x(), m_pos.y() }, glm::vec2{ m_dim.x * m_scale.x, m_dim.y * m_scale.y}, m_tc, m_sprite_color);
//     }

//     void set_position(int x, int y)
//     {
//         m_model_dirty = true;
//         m_pos.m_x = static_cast<float>(x);
//         m_pos.m_y = static_cast<float>(y);
//     }
//     void set_rotation(float r)
//     {
//         m_model_dirty = true;
//         m_rotation = glm::radians(r);
//     }
//     void set_scale(float sx, float sy)
//     {
//         m_scale.x = sx;
//         m_scale.y = sy;
//     }
//     void set_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
//     {
//         m_sprite_color.r = r;
//         m_sprite_color.g = g;
//         m_sprite_color.b = b;
//         m_sprite_color.a = a;
//     }
//     void set_color(const glm::u8vec4& c) { m_sprite_color = c; }

//     void update(std::uint64_t delta_time) 
//     {
//         (void) delta_time;
//         if(m_animate_alpha) {
//             m_sprite_color.a += 5;
//         }
//     }

//     void animate_alpha(bool enable) { m_animate_alpha = enable; }
// private:
//     glm::vec4 m_tc{ 0.f, 0.f, 1.0f, 1.0f };

//     glm::vec2 m_dim{ };
//     point<float> m_half_dim{ };

//     // position
//     point<float> m_pos{ };
//     // center of rotation
//     point<float> m_rot_pos{ };

//     glm::u8vec4 m_sprite_color{ 255, 255, 255, 255 };
//     bool m_animate_alpha{ false };
//     //glm::vec3 m_sprite_color{ 1.0f, 0.5f, 0.5f };

//     float m_rotation{ 0 };
//     glm::vec3 m_scale{ 1.0f };

//     glm::mat4 m_model{ 1.0f };
//     bool m_model_dirty{ true };
// };

// std::map<int, rect<int>>& create_test_tilemap()
// {
//     static std::map<int, rect<int>> tilemap;
//     if(tilemap.empty()) {
//         int ch = 0;
//         for(int y = 0; y != 22; ++y) {
//             for(int x = 0; x != 49; ++x) {
//                 //tilemap.emplace(std::make_pair(c++, rect<int>::from(x * 32, y * 32, 32, 32)));
//                 tilemap.emplace(std::make_pair(ch++, rect<int>::from(x * 16, y * 16, 16, 16)));
//             }
//         }
//     }
//     return tilemap;
// }

template<int N>
class average_time final : public tr::scoped_object
{
public:
    average_time() {}
    ~average_time() {}
    
    void apply() override
    {
        m_start_time = SDL_GetTicksNS();
    }

    void unapply() override
    {
        std::uint64_t delta_time = SDL_GetTicksNS() - m_start_time;
        if(m_samples.size() >= N) {
            m_accumulator -= m_samples.front();
            m_samples.pop_front();
        }
        m_accumulator += delta_time;
        m_samples.emplace_back(delta_time);
    }
    double average() const 
    { 
        if(m_samples.size() == 0) {
            return 0;
        }
        return static_cast<double>(m_accumulator) / (1000000.0 * static_cast<double>(sizeof(m_samples.size())));
        //return static_cast<double>(std::accumulate(m_samples.begin(), m_samples.end(), 0)) / (1000000.0 * static_cast<double>(sizeof(m_samples.size())));
    }
private:
    std::deque<std::uint64_t> m_samples;
    std::uint64_t m_start_time{ 0 };
    std::uint64_t m_accumulator{ 0 };
};



glm::mat4 calc_view_matrix(const flecs::entity& player, float scaling)
{
    glm::vec3 pos{ 
        player.get<rl::map_location>().x * scaling,
        player.get<rl::map_location>().y * scaling,
        0.f 
    };
    return glm::lookAt(pos, pos + glm::vec3(0, 0, -1.f), glm::vec3(0, 1.f, 0));
}



void draw(SkCanvas* canvas)
{
    const SkScalar scale = 256.0f;
    const SkScalar R = 0.45f * scale;
    const SkScalar TAU = 6.2831853f;
    SkPath path;
    path.moveTo(R, 0.0f);
    for (int i = 1; i < 7; ++i) {
        SkScalar theta = 3 * i * TAU / 7;
        path.lineTo(R * cos(theta), R * sin(theta));
    }
    path.close();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SK_ColorLTGRAY);
    canvas->translate(0.5f * scale, 0.5f * scale);
    canvas->drawPath(path, p);
}

#include "include/gpu/ganesh/gl/GrGLAssembleInterface.h"
#include "include/gpu/ganesh/gl/GrGLDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnested-anon-types"
#  include "include/gpu/ganesh/GrBackendSurface.h"
#pragma clang diagnostic pop
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"

static GrGLFuncPtr sdl3_get(void* ctx, const char name[])
{
    // Avoid calling for EGL procs.
    // We don't expect it to ever succeed, but somtimes it returns non-null anyway.
    if (0 == SDL_strncmp(name, "egl", 3)) {
        return nullptr;
    }

    SkASSERT(nullptr == ctx);
    return SDL_GL_GetProcAddress(name);
}

sk_sp<const GrGLInterface> MakeGLAD()
{
    return GrGLMakeAssembledInterface(nullptr, sdl3_get);
}

void skia_test(tr::window_object& main_window, tr::pipeline_factory& engine, int width, int height)
{
    tr::ez_texture_renderer ez_render(engine);
    auto to{ engine.create_empty_texture(width, height, tr::data_format::RGBA) };

    main_window.set_view_port(0, 0, width, height);
    main_window.set_clear_color(0.2f, 0.2f, 0.2f, 1.0f);

    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);

    auto surface = getSkiaInstance().CreateSurface(width, height);

    bool running{ true };
    while(running) {
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type == SDL_EVENT_QUIT) {
                //End the main loop
                running = false;
            } else if(e.type == 4) {
                width = e.window.data1;
                height = e.window.data2;

                main_window.set_view_port(0, 0, width, height);
                surface->Resize(width, height);

            } else if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(main_window.window())) {
                running = false;
            }
        }

        auto canvas = surface->getCanvas();

        canvas->clear(SK_ColorTRANSPARENT);

        draw(canvas);

        SkPaint p2;
        p2.setAntiAlias(true);
        p2.setColor(SK_ColorCYAN);
        p2.setStyle(SkPaint::kFill_Style);
        canvas->drawRect(SkRect{ 200, 200, 300, 250 }, p2);

        // Update texture with new canvas data.
        to->update(width, height, surface->getPixels());

        // clear main window.
        main_window.clear();

        // Render texture.
        ez_render.render(to);

        //glFlush();
        main_window.swap();
    }
    // Release the resources held.
    ez_render.release();

    std::exit(0);
}

int main(int argc, char* argv[])
{
    auto console = spdlog::stdout_color_mt("console");

    bool windowed{ false };
    size_t width{ 1440 };
    size_t height{ 960 };
    int verbosity{ 0 };
    std::string resource_path;

    int sdf_padding{ 3 };
    int sdf_edge{ 128 };
    float sdf_scale{ 64.f };

    argparse::ArgumentParser program(argv[0], "1.0", argparse::default_arguments::none);
    program.add_argument("--help")
        .action([&](const std::string& s) { std::cout << s << program << std::endl; })
        .default_value(false)
        .implicit_value(true)
        .nargs(0)
        .help("shows help message");
    program.add_argument("-V", "--verbose").action([&](const auto&) { ++verbosity; }).append().default_value(false).implicit_value(true).nargs(0);
    program.add_argument("-w", "--width").default_value(width).nargs(1).scan<'d', size_t>().store_into(width);
    program.add_argument("-h", "--height").default_value(height).nargs(1).scan<'d', size_t>().store_into(height);
    program.add_argument("--windowed").default_value(windowed).nargs(0).implicit_value(true).store_into(windowed);
    program.add_argument("-r", "--resources", "--resource-path").default_value("resources").nargs(1).store_into(resource_path);
    program.add_argument("--font-scale").default_value(sdf_scale).scan<'g', float>().nargs(1).help("The font scale to apply. Kind of font height.");
    program.add_argument("--padding").default_value(sdf_padding).scan<'d', int>().nargs(1).help("The padding around the glyph.").store_into(sdf_padding);
    program.add_argument("--edge").default_value(sdf_edge).scan<'d', int>().nargs(1).help("The edge value.").store_into(sdf_edge);
    
    argparse::ArgumentParser sdf_command("sdf");
    sdf_command.add_description("Generate a signed distance field from a given image.");
    sdf_command.add_argument("input").help("The input fone file.").nargs(1).required();
    sdf_command.add_argument("output").help("The output SDF image file.").nargs(1).required();
    program.add_subparser(sdf_command);

    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        spdlog::critical("Parsing command line arguments failed. {}", err.what());
        // Print help for arguments.
        std::cout << program;
        std::exit(1);
    }

    sdf_scale = program.get<float>("--font-scale");

    if(verbosity > 1) {
        spdlog::set_level(spdlog::level::debug);
    } else if(verbosity > 0) {
        spdlog::set_level(spdlog::level::info);
    } else {
        spdlog::set_level(spdlog::level::warn);
    }

    // Check if we are running the sdf command.
    if(program.is_subcommand_used("sdf")) {
        const auto& input_file = sdf_command.get<std::string>("input");
        const auto& output_file = sdf_command.get<std::string>("output");

        spdlog::info("Generating SDF from {} to {}", input_file, output_file);
        spdlog::info("  pixel scale: {}", sdf_scale);
        spdlog::info("  padding: {}", sdf_padding);
        spdlog::info("  edge: {}", sdf_edge);

        try {
            tr::font::generate_sdf_image(input_file, output_file, sdf_padding, sdf_edge, sdf_scale);
        } catch(const std::runtime_error& e) {
            spdlog::critical("SDF generation failed: {}", e.what());
            std::exit(1);
        }
        std::exit(0);
    }


    //main_window.set_clear_color(0.2f, 0.2f, 0.2f, 1.f);

    //auto skia = getSkiaInstance();
    skia_test(main_window, graphics_engine, width, height);
    //auto surface = getSkiaInstance().CreateSurface(width, height);

    // auto m_interface = MakeGLAD();
    // if(!m_interface) {
    //     spdlog::critical("GrGLMakeNativeInterface() returned null\n");
    //     std::exit(1);
    // }
    
    // auto m_context = GrDirectContexts::MakeGL(m_interface);
    // if(!m_context) {
    //     spdlog::critical("GrDirectContext returned null\n");
    //     std::exit(1);
    // }

    // SkImageInfo info = SkImageInfo::MakeN32Premul(width, height);
    // auto surface = SkSurfaces::RenderTarget(m_context.get(), skgpu::Budgeted::kNo, info);
    // if(!surface) {
    //     spdlog::critical("SkSurfaces::RenderTarget returned null\n");
    //     std::exit(1);
    // }
    // auto canvas = surface->getCanvas();
    

    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////
    // RL TESTING
    // file_notifier notifier;
    // notifier.watch(resource_path);

    rl::dungeon_map map1;
    nlohmann::json map_control = tr::resource::load_json("map.json");
    map1.generate(map_control.value("width", 128), map_control.value("height", 128), map_control);
    //std::this_thread::sleep_for(10s);
    //std::exit(1);
    ///////////////////////////////////////////////////////////
    ///////////////////////////////////////////////////////////

    bool show_imgui{ false };

    init_imgui(main_window);

    // bool show_demo_window{ true };
    bool resize{ true };

    tr::framebuffer fbo{ graphics_engine.create_framebuffer(width, height) };

    auto vto{ graphics_engine.create_vertex_object() };

    flecs::world ecs;

    // ecs.system<position, const velocity>("Move")
    //     .each([](flecs::entity e, position& pos, const velocity& vel) {
    //         pos.x += vel.x;
    //         pos.y += vel.y;
    //         spdlog::info("Entity {} moved to ({}, {})", e.id(), pos.x, pos.y);
    //     });

    ecs.system<health, int>("Damage")
        .each([](flecs::entity e, health& h, int damage) {
            if(h.hp > 0) {
                h.hp -= damage;
                spdlog::info("Entity {} took damage, new health: {}/{}", e.id(), h.hp, h.max_hp);
            } else {
                spdlog::info("Entity {} is already dead", e.id());
            }
        });


    // auto enemy1 = ecs.entity("Enemy")
    //     .set<position>({ 0.0f, 0.0f })
    //     .set<velocity>({ 0.1f, 0.1f })
    //     .set<health>({ 100, 100 });

    // The running flag
    bool running{ true };

    ImGuiIO& io = ImGui::GetIO();
    auto font_data = tr::resource::load_binary("fonts/roboto/Roboto-VariableFont_wdth,wght.ttf");
    ImFontConfig font_cfg = ImFontConfig();
    font_cfg.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(font_data.data(), static_cast<int>(font_data.size()), 20.0f, &font_cfg);
    io.DisplaySize = ImVec2(width, height);

    //tr::font square_font = tr::font::load(graphics_engine, "fonts/arial.png", "fonts/arial.json");
    //tr::font square_font = tr::font::load(graphics_engine, "fonts/arial.ttf", sdf_padding, sdf_edge, sdf_scale);
    //tr::font square_font = tr::font::load(graphics_engine, "fonts/square.ttf", sdf_padding, sdf_edge, sdf_scale);
    tr::font square_font = tr::font::load(graphics_engine, "fonts/square.png", "fonts/square.json");
    //tr::font square_font = tr::font::load(graphics_engine, "fonts/roboto/Roboto-VariableFont_wdth,wght.ttf", sdf_padding, sdf_edge, sdf_scale);
    tr::shader_ptr sdf_shader{ graphics_engine.get_shader("sdf_text") };

    // glm::mat4 camera = tr::camera_create_ortho(0.0f, main_window.width<float>(), main_window.height<float>(), 0.0f, -1.0f, 1.0f);
    glm::mat4 camera = tr::camera_create_ortho(-main_window.width<float>()/2.f, main_window.width<float>()/2.f, main_window.height<float>()/2.0f, -main_window.height<float>()/2.0f, -1.0f, 1.0f);
    sdf_shader->apply();
    sdf_shader->set_uniform("projection", camera, sizeof(glm::mat4));
    
    sdf_shader->set_uniform("model", glm::mat4{ 1.0 }, sizeof(glm::mat4));
    auto mr_model_id = sdf_shader->get_uniform_id("model");

    // Render stuff to the display, basic vertex/texture shader for the moment.
    tr::shader_ptr screen_shader{ graphics_engine.get_shader("basic_texture") };
    tr::shader_ptr ui_shader{ graphics_engine.get_shader("ui_shader") };
    ui_shader->apply();
    ui_shader->set_uniform("projection", camera, sizeof(glm::mat4));
    {
        //const glm::vec3 pos{ 0.0f };
        //auto model_view = glm::lookAt(pos, pos + glm::vec3(0, 0, -1.f), glm::vec3(0, 1.f, 0));
        //auto model_view = glm::translate(glm::mat4{ 1.0 }, glm::vec3(-width/2.f, -height/2.f, 0)); 
        glm::mat4 model_view{ 1.0 };
        ui_shader->set_uniform("model_view", model_view, sizeof(glm::mat4));
    }
    
    tr::color_target_description alpha_blend_desc {
        .m_blend_enabled = true,
        .m_src_color_blend_factor = tr::blend_factor::src_alpha,
        .m_dst_color_blend_factor = tr::blend_factor::one_minus_src_alpha,
        .m_src_alpha_blend_factor = tr::blend_factor::src_alpha,
        .m_dst_alpha_blend_factor = tr::blend_factor::one_minus_src_alpha,
        .m_color_blend_op = tr::blend_op::add,
        .m_alpha_blend_op = tr::blend_op::add,
    };
    tr::color_target_ptr alpha_blend_ct{ graphics_engine.create_color_target(alpha_blend_desc) };

    tr::color_target_description no_alpha_blend_desc {
        .m_blend_enabled = true,
        .m_src_color_blend_factor = tr::blend_factor::src_alpha,
        .m_dst_color_blend_factor = tr::blend_factor::zero,
        .m_src_alpha_blend_factor = tr::blend_factor::one_minus_src_alpha,
        .m_dst_alpha_blend_factor = tr::blend_factor::one,
        .m_color_blend_op = tr::blend_op::add,
        .m_alpha_blend_op = tr::blend_op::add,
    };
    tr::color_target_ptr no_alpha_blend_ct{ graphics_engine.create_color_target(no_alpha_blend_desc) };

    map_render mr(map1, square_font);

    tr::sprite_batcher_2d sb_entities{ graphics_engine, square_font.texture() };
    tr::sprite_batcher_2d sb_map{ graphics_engine, square_font.texture() };

    sdf_shader->bind_texture({ "sdf" }, square_font.texture());

    graphics_engine.set_culling(tr::cull_face::back, tr::winding::ccw);
    bool cull{ false };

    float font_pixel_size = 0.55f;

    auto player = ecs.entity("Player")
        .set<rl::map_location>( map1.get_spawn_points().front() )
        .set<health>({ 100, 100 })
        //.set<font_sprite>({ square_font, '@' })
    ;

    spdlog::debug("Spawn Location: {},{}", player.get<rl::map_location>().x, player.get<rl::map_location>().y);

    glm::mat4 map_model{ 1.0 };
    bool map_model_changed{ true };

    // re-calc the view matrix on start
    map_model = calc_view_matrix(player, square_font.pixel_scale() * font_pixel_size);

    // UI::user_interface ui{ graphics_engine, "ui.cfg", static_cast<int>(width), static_cast<int>(height) };
    // Create a window to render the log information.
    // ui.create_widget("border", glm::vec4{ 0.0f, height * 0.8f, width, height }, glm::u8vec4{ 210, 180, 140, 255 }, 3.0f); // rgba(210, 180, 140, 1)
    
    // ui.create_widget("border", tr::rect{  0, static_cast<int>(height * 0.8f), static_cast<int>(width * 0.8f), static_cast<int>(height) }, 0, UI::border_widget_desc{ glm::u8vec4{ 210, 180, 140, 255 }, 3.f });
    // UI::widget_ptr log_window = ui.create_widget("text", tr::rect{  0, static_cast<int>(height * 0.8f), static_cast<int>(width * 0.8f), static_cast<int>(height) }.inset(12), 1);

    // log_window->message("Testing 1 2 3.");
    // log_window->message("a. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("b. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("c. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("e. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("f. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("g. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("h. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("i. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("j. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    // log_window->message("k. Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.");
    
    tr::scoped_object_ptr map_clip_scope{ graphics_engine.create_clip_scope(0, height * 0.2f, width, height * 0.8f) };

    // auto surface = get_skia_instance().create_surface(100, 100);

    //The event data
    SDL_Event e;
    SDL_zero(e);
    //The main loop
#ifdef __EMSCRIPTEN__
    // For an Emscripten build we are disabling file-system access, so let's not attempt to do a fopen() of the imgui.ini file.
    // You may manually call LoadIniSettingsFromMemory() to load settings from your own storage.
    io.IniFilename = nullptr;
    EMSCRIPTEN_MAINLOOP_BEGIN {
#else // !__EMSCRIPTEN__
    while(running) {
#endif // __EMSCRIPTEN__

        //Get event data
        while(SDL_PollEvent(&e)) {
            
            // if(!ui.handle_event(e)) {
            if(true) {

                ImGui_ImplSDL3_ProcessEvent(&e);

                //If event is quit type
                if(e.type == SDL_EVENT_QUIT) {
                    //End the main loop
                    running = false;
                } else if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(main_window.window())) {
                    running = false;
                } else if(e.type == SDL_EVENT_WINDOW_RESIZED) {
                    width = e.window.data1;
                    height = e.window.data2;
                    resize = true;
                } else if(e.type == SDL_EVENT_WINDOW_MAXIMIZED) {
                    // width and height don't come from e.window.data1/data2
                    int w, h;
                    SDL_GetWindowSize(main_window.window(), &w, &h);
                    width = static_cast<size_t>(w);
                    height = static_cast<size_t>(h);
                    resize = true;
                } else if(e.type == SDL_EVENT_KEY_UP) {
                    if(e.key.scancode == SDL_SCANCODE_GRAVE) {
                        show_imgui = !show_imgui;
                    } else if(e.key.scancode == SDL_SCANCODE_C) {
                        cull = !cull;
                        graphics_engine.enable_culling(cull);
                    } else if(e.key.scancode == SDL_SCANCODE_W || e.key.scancode == SDL_SCANCODE_UP) {
                        player.get_mut<rl::map_location>().y -= 1;
                    } else if(e.key.scancode == SDL_SCANCODE_S || e.key.scancode == SDL_SCANCODE_DOWN) {
                        player.get_mut<rl::map_location>().y += 1;
                    } else if(e.key.scancode == SDL_SCANCODE_A || e.key.scancode == SDL_SCANCODE_LEFT) {
                        player.get_mut<rl::map_location>().x -= 1;
                    } else if(e.key.scancode == SDL_SCANCODE_D || e.key.scancode == SDL_SCANCODE_RIGHT) {
                        player.get_mut<rl::map_location>().x += 1;
                    } else if(e.key.scancode == SDL_SCANCODE_R) {
                        map1.generate(64, 64, map_control);
                        mr.update_map(map1);
                        player.set<rl::map_location>( map1.get_spawn_points().front() );
                    }
                    map_model = calc_view_matrix(player, square_font.pixel_scale() * font_pixel_size);
                    map_model_changed = true;

                } else if(e.type == SDL_EVENT_MOUSE_WHEEL) {
                    if(e.wheel.y > 0) {
                        font_pixel_size *= 1.05f;
                    } else if(e.wheel.y < 0) {
                        font_pixel_size /= 1.05f;
                    }
                    map_model = calc_view_matrix(player, square_font.pixel_scale() * font_pixel_size);
                    map_model_changed = true;
                    mr.schedule_update();
                } else if(e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    // for debug
                    glm::vec3 pos{ e.button.x, e.button.y, 0.f };
                    map_model = glm::lookAt(pos, pos + glm::vec3(0, 0, -1.f), glm::vec3(0, 1.f, 0));
                    map_model_changed = true;
                    spdlog::debug("mouse: {},{}; pos: {},{}", e.button.x, e.button.y, pos.x, pos.y);
                }
            }
        }

        if(SDL_GetWindowFlags(main_window.window()) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(10);
            continue;
        }

        if(resize) {
            //ImVec2 v = ImGui::GetContentRegionAvail();
            //spdlog::info("Resize content size {} x {}", v.x, v.y);
            //fbo.resize(static_cast<size_t>(v.x), static_cast<size_t>(v.y));
            // spdlog::info("Resize content size {} x {}", width, height);
            fbo.resize(width, height);

            camera = tr::camera_create_ortho(
                -main_window.width<float>() / 2.f, 
                 main_window.width<float>() / 2.f, 
                 main_window.height<float>() / 2.f, 
                -main_window.height<float>() / 2.f, 
                -1.0f, 
                1.0f
            );
            // mr.resize(width, height);
            // ui.resize(width, height);
        }

        const bool progress = ecs.progress();
        if(!progress) {
            spdlog::warn("ECS progress failed, exiting.");
            running = false;
            continue;
        }


        // ImGui::Render();
        main_window.set_view_port(0, 0, width, height);
        main_window.clear();

        // auto canvas = surface->getCanvas();
    // SkPaint paint1, paint2, paint3;

    // paint1.setAntiAlias(true);
    // paint1.setColor(SkColorSetRGB(255, 0, 0));
    // paint1.setStyle(SkPaint::kFill_Style);

    // paint2.setAntiAlias(true);
    // paint2.setColor(SkColorSetRGB(0, 136, 0));
    // paint2.setStyle(SkPaint::kStroke_Style);
    // paint2.setStrokeWidth(SkIntToScalar(3));

    // paint3.setAntiAlias(true);
    // paint3.setColor(SkColorSetRGB(136, 136, 136));

    // sk_sp<SkTextBlob> blob1 = SkTextBlob::MakeFromString("Skia!", SkFont(nullptr, 64.0f, 1.0f, 0.0f));
    // sk_sp<SkTextBlob> blob2 = SkTextBlob::MakeFromString("Skia!", SkFont(nullptr, 64.0f, 1.5f, 0.0f));

    // canvas->clear(SK_ColorWHITE);
    // canvas->drawTextBlob(blob1.get(), 20.0f, 64.0f, paint1);
    // canvas->drawTextBlob(blob1.get(), 20.0f, 144.0f, paint2);
    // canvas->drawTextBlob(blob2.get(), 20.0f, 224.0f, paint3);        // canvas->clear(SK_ColorWHITE);
        // SkPaint p;
        // p.setColor(SK_ColorCYAN);
        // p.setStyle(SkPaint::kFill_Style);
        // canvas->drawRect(SkRect{ 0, 0, 50, 50 }, p);


        if(show_imgui) {
            // Start the Dear ImGui frame
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();
        }


        if(map_model_changed) {
            sdf_shader->apply();
            sdf_shader->set_uniform(mr_model_id, map_model, sizeof(glm::mat4));
            map_model_changed = false;
        }

        if(mr.is_updated()) {
            sb_map.begin();
            // mr.draw(sb_map, font_pixel_size);
        }
        
        // {
        //     tr::scope_guard cs{ *map_clip_scope };
        //     alpha_blend_ct->apply();
        //     // render map.
        //     sb_map.render(sdf_shader);

        //     // Render player entity
        //     sb_entities.begin();
        //     no_alpha_blend_ct->apply();
        //     square_font.draw(sb_entities, player.get<rl::map_location>().x * square_font.pixel_scale(), (player.get<rl::map_location>().y) * square_font.pixel_scale(), font_pixel_size, '@', glm::u8vec4{ 255, 0, 0, 255 });
        //     sb_entities.render(sdf_shader);
        // }

        // Render UI elements to off-screen texture, then to FBO then to screen.
        {
            //tr::scope_guard buffer(fbo);
            // UI drawing
            //alpha_blend_ct->apply();
//            ui.render(ui_shader);
            /// UI drawing -- ends
        }
        // render fbo texture to screen
        //fbo.render(screen_shader);

        if(show_imgui) {
            ImGui::Begin("Game");
            // Render the FBO texture to an imgui window.
            // ImGui::Image(fbo.texture_id(), ImVec2(fbo.widthf(), fbo.heightf()), ImVec2(0.f, 1.f), ImVec2(1.f, 0.f));
            ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);

            if(ImGui::SliderFloat("Font Scale", &font_pixel_size, 0.1f, 100.f, "%.3f", ImGuiSliderFlags_ClampOnInput)) {
                mr.schedule_update();
            }

            ImGui::End();

            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

            // Update and Render additional Platform Windows
            if(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
                SDL_Window* backup_current_window = SDL_GL_GetCurrentWindow();
                SDL_GLContext backup_current_context = SDL_GL_GetCurrentContext();
                ImGui::UpdatePlatformWindows();
                ImGui::RenderPlatformWindowsDefault();
                SDL_GL_MakeCurrent(backup_current_window, backup_current_context);
            }
        }

        // draw(canvas);
   
        // Update the surface
        main_window.swap();

        resize = false;
    } // while(running)
#ifdef __EMSCRIPTEN__
    EMSCRIPTEN_MAINLOOP_END;
#endif // __EMSCRIPTEN__

    // skia.shutdown();

    //Clean up imgui
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    
    // Clean up window
    main_window.destroy();
    main_window.quit();

    return 0;
}
