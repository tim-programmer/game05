#pragma once

#include <memory>
#include <string_view>
#include <vector>
#include <utility>

namespace tr {

    enum class uniform_type
    {
        float1,
        vec2,
        vec3,
        vec4,
        double1,
        dvec2,
        dvec3,
        dvec4,
        int1,
        int2,
        int3,
        int4,
        unsigned1,
        uvec2,
        uvec3,
        uvec4,
        bool1,
        bvec2,
        bvec3,
        bvec4,
        mat2,
        mat3,
        mat4,
        mat2x3,
        mat2x4,
        mat3x2,
        mat3x4,
        mat4x2,
        mat4x3,
        dmat2,
        dmat3,
        dmat4,
        dmat2x3,
        dmat2x4,
        dmat3x2,
        dmat3x4,
        dmat4x2,
        dmat4x3,
        sampler1D,
        sampler2D,
        sampler3D,
        samplerCube,
        sampler1DShadow,
        sampler2DShadow,
        sampler1DArray,
        sampler2DArray,
        sampler1DArrayShadow,
        sampler2DArrayShadow,
        sampler2DMS,
        sampler2DMSArray,
        samplerCubeShadow,
        samplerBuffer,
        sampler2DRect,
        sampler2DRectShadow,
        isampler1D,
        isampler2D,
        isampler3D,
        isamplerCube,
        isampler1DArray,
        isampler2DArray,
        isampler2DMS,
        isampler2DMSArray,
        isamplerBuffer,
        isampler2DRect,
        usampler1D,
        usampler2D,
        usampler3D,
        usamplerCube,
        usampler1DArray,
        usampler2DArray,
        usampler2DMS,
        usampler2DMSArray,
        usamplerBuffer,
        usampler2DRect,
        image1D,
        image2D,
        image3D,
        image2DRect,
        imageCube,
        imageBuffer,
        image1DArray,
        image2DArray,
        image2DMS,
        image2DMSArray,
        iimage1D,
        iimage2D,
        iimage3D,
        iimage2DRect,
        iimageCube,
        iimageBuffer,
        iimage1DArray,
        iimage2DArray,
        iimage2DMS,
        iimage2DMSArray,
        uimage1D,
        uimage2D,
        uimage3D,
        uimage2DRect,
        uimageCube,
        uimageBuffer,
        uimage1DArray,
        uimage2DArray,
        uimage2DMS,
        uimage2DMSArray,
        atomic_uint,
    };

    struct uniform_impl;

    class uniform_object final
    {
    public:
        ~uniform_object();

        // movable
        uniform_object(uniform_object&&) noexcept = default;
        uniform_object& operator=(uniform_object&&) noexcept = default;
    private:
        std::unique_ptr<uniform_impl> m_pimpl;

        uniform_object(std::unique_ptr<uniform_impl>&& impl);
        static uniform_object create(std::string_view api);

        // not trivally instantiable.
        uniform_object() = delete;
        // not copyable
        uniform_object(const uniform_object&) noexcept = delete;
        uniform_object& operator=(const uniform_object&) noexcept = delete;
    };

}
