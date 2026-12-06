#include <spdlog/spdlog.h>
#include <glad/gl.h>

#include "tr_window.h"
#include "core_util.h"

namespace {

std::string set_gl_version_attributes()
{
    // Decide GL+GLSL versions
// #if defined(IMGUI_IMPL_OPENGL_ES2)
//     // GL ES 2.0 + GLSL 100 (WebGL 1.0)
//     const char* glsl_version = "#version 100";
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
// #elif defined(IMGUI_IMPL_OPENGL_ES3)
//     // GL ES 3.0 + GLSL 300 es (WebGL 2.0)
//     const char* glsl_version = "#version 300 es";
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
// #elif defined(__APPLE__)
//     // GL 3.2 Core + GLSL 150
//     const char* glsl_version = "#version 150";
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG); // Always required on Mac
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
//     SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
// #else
    // GL 3.3 + GLSL 150
    const char* glsl_version = "#version 150";
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
// #endif
    return glsl_version;
}

}

namespace tr {

    window_object::window_object() = default;

    window_object::window_object(std::string_view caption, bool fullscreen)
        : m_caption(caption)
        , m_fullscreen(fullscreen)
    {
    }

    window_object::window_object(window_object&& other) noexcept
        : m_caption(std::move(other.m_caption))
        , m_window(other.m_window)
        , m_context(other.m_context)
        , m_glsl_version(std::move(other.m_glsl_version))
        , m_initialised(other.m_initialised)
        , m_fullscreen(other.m_fullscreen)
    {
        other.m_window = nullptr;
        other.m_context = nullptr;
        other.m_initialised = false;
    }

    window_object& window_object::operator=(window_object&& other) noexcept
    {
        if (this == &other)
            return *this;

        destroy();
        m_caption = std::move(other.m_caption);
        m_window = other.m_window;
        m_context = other.m_context;
        m_glsl_version = std::move(other.m_glsl_version);
        m_initialised = other.m_initialised;
        m_fullscreen = other.m_fullscreen;
        other.m_window = nullptr;
        other.m_context = nullptr;
        other.m_initialised = false;
        return *this;
    }

    window_object::~window_object()
    {
        destroy();
    }

    void window_object::init()
    {
        if (m_initialised)
            return;
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
            log_throw("SDL could not initialize! SDL error: {}\n", SDL_GetError());
        m_initialised = true;
    }

    bool window_object::create(int width, int height)
    {
        init();
        m_glsl_version = set_gl_version_attributes();

        // Create window with graphics context
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
        
        SDL_WindowFlags window_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY; 
        if (m_fullscreen)
            window_flags |= SDL_WINDOW_FULLSCREEN;

        m_window = SDL_CreateWindow(m_caption.c_str(), width, height, window_flags);
        if (!m_window) {
            spdlog::critical("Window could not be created! SDL error: {}", SDL_GetError());
            return false;
        }

        m_context = SDL_GL_CreateContext(m_window);
        if (!m_context) {
            spdlog::critical("SDL_GL_CreateContext(): {}", SDL_GetError());
            SDL_DestroyWindow(m_window);
            m_window = nullptr;
            return false;
        }

        SDL_GL_MakeCurrent(m_window, m_context);

        const int version = gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress);
        if (version != 0) {
            spdlog::info("OpenGL version: {}.{}", GLAD_VERSION_MAJOR(version), GLAD_VERSION_MINOR(version));
            spdlog::info("OpenGL vendor: {}", (const char*)glGetString(GL_VENDOR));
            spdlog::info("OpenGL renderer: {}", (const char*)glGetString(GL_RENDERER));
            spdlog::info("OpenGL GLSL version: {}", (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION));

            SDL_GL_SetSwapInterval(1); // Enable vsync
            SDL_SetWindowPosition(m_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            SDL_ShowWindow(m_window);
            return true;
        }

        spdlog::critical("Failed to load OpenGL functions.");
        SDL_GL_DestroyContext(m_context);
        m_context = nullptr;
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
        return false;
    }

    void window_object::destroy()
    {
        if(m_window != nullptr) {
            if(m_context != nullptr) {
                SDL_GL_DestroyContext(m_context);
                m_context = nullptr;
            }
        
            SDL_DestroyWindow(m_window);
            m_window = nullptr;
        }
        quit();
    }

    void window_object::quit()
    {
        if(m_initialised)
        {
            SDL_Quit();
            m_initialised = false;
        }
    }

    void window_object::swap()
    {
        SDL_GL_SwapWindow(m_window);
    }
}
