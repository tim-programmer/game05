#include <spdlog/spdlog.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-zero-variadic-macro-arguments"
#  include "include/core/SkGraphics.h"
#pragma clang diagnostic pop

#include "skia_instance.h"

SkiaInstance& getSkiaInstance()
{
    static SkiaInstance instance;
    return instance;
}

SkiaInstance::SkiaInstance()
{
    SkGraphics::Init();
}

SkiaInstance::SurfacePtr SkiaInstance::CreateSurface(int width, int height)
{
    return std::make_shared<SkiaInstance::Surface>(width, height);
}

void SkiaInstance::Flush()
{
    // not strictly nescessary, but keeping it for consistency.
}

void SkiaInstance::Shutdown()
{
    // not strictly nescessary, but keeping it for consistency.
}

SkiaInstance::Surface::Surface(int width, int height)
{
    const SkImageInfo info{ SkImageInfo::MakeN32Premul(width, height) };
    // allocate backing store memory
    m_pixel_buffer.resize(info.computeByteSize(info.minRowBytes()));
    m_surface = SkSurfaces::WrapPixels(info, &m_pixel_buffer[0], info.minRowBytes());
    if(!m_surface) {
        spdlog::critical("surface was null");
        throw std::runtime_error("");
    }
}

void SkiaInstance::Surface::Resize(int width, int height)
{
    // not thread safe

    if(width <= 0 || height <= 0) {
        spdlog::warn("Not resizing surface as too small or negative. {}x{}", width, height);
        return;
    }

    const SkImageInfo info{ SkImageInfo::MakeN32Premul(width, height) };
    m_pixel_buffer.resize(info.computeByteSize(info.minRowBytes()));
    m_surface = SkSurfaces::WrapPixels(info, &m_pixel_buffer[0], info.minRowBytes());
    if(!m_surface) {
        spdlog::critical("surface was null");
        throw std::runtime_error("");
    }
}

#if 0
// Attempt to use skia GL rendering
// SkiaInstance::SkiaInstance()
// {
//     spdlog::debug("SkiaInstance constructor.");
//     m_interface = MakeGLADInterface();
//     if(!m_interface) {
//         spdlog::critical("GrGLMakeNativeInterface() returned null\n");
//         throw std::runtime_error("");
//     }
    
//     m_context = GrDirectContexts::MakeGL(m_interface);
//     if(!m_context) {
//         spdlog::critical("GrDirectContext returned null\n");
//         throw std::runtime_error("");
//     }
// }

// sk_sp<SkSurface> SkiaInstance::CreateSurface(int width, int height)
// {
//     spdlog::debug("SkiaInstance Creating surface {}x{}.", width, height);
//     SkImageInfo info = SkImageInfo::MakeN32Premul(width, height);
//     auto surface = SkSurfaces::RenderTarget(m_context.get(), skgpu::Budgeted::kNo, info);
//     if(!surface) {
//         spdlog::critical("SkSurfaces::RenderTarget returned null\n");
//         throw std::runtime_error("");
//     }
//     return surface;
// }

// void SkiaInstance::Shutdown()
// {
//     m_context.reset();
//     m_interface.reset();
// }

// #include "include/gpu/ganesh/gl/GrGLAssembleInterface.h"
// #include "include/gpu/ganesh/gl/GrGLDirectContext.h"
// #include "include/gpu/ganesh/SkSurfaceGanesh.h"

// static GrGLFuncPtr SDL3Get(void* ctx, const char name[])
// {
//     // Avoid calling for EGL procs.
//     // We don't expect it to ever succeed, but somtimes it returns non-null anyway.
//     if (0 == SDL_strncmp(name, "egl", 3)) {
//         return nullptr;
//     }
//     // spdlog::debug("SkiaInstance Creating interface function {}.", name);

//     SkASSERT(nullptr == ctx);
//     return SDL_GL_GetProcAddress(name);
// }

// sk_sp<const GrGLInterface> SkiaInstance::MakeGLADInterface()
// {
//     return GrGLMakeAssembledInterface(nullptr, SDL3Get);
// }

// void SkiaInstance::Flush()
// {
//     context->flush(m_surface.get(), SkSurfaces::BackendSurfaceAccess::kPresent, GrFlushInfo());
//     context->submit();
// }

#endif // 0
