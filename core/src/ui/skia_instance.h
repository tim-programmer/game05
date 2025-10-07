#pragma once

#include <memory>
#include <vector>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-zero-variadic-macro-arguments" 
#pragma clang diagnostic ignored "-Wnested-anon-types"
#  include "include/core/SkSurface.h"
#  include "include/core/SkCanvas.h"
#  include "include/core/SkPath.h"
#  include "include/effects/SkGradientShader.h"
#pragma clang diagnostic pop

class SkiaInstance
{
public:
    class Surface 
    {
    public:
        Surface(int width, int height);
        const std::vector<uint8_t>& getPixels() const { return m_pixel_buffer; }
        SkCanvas* getCanvas() { return m_surface->getCanvas(); }
        void Resize(int width, int height);
    private:
        Surface() = delete;
        sk_sp<SkSurface> m_surface;
        std::vector<uint8_t> m_pixel_buffer;
    };
    using SurfacePtr = std::shared_ptr<Surface>;

    SkiaInstance();
    SurfacePtr CreateSurface(int width, int height);
    void Shutdown();
    void Flush();
};

SkiaInstance& getSkiaInstance();
