#pragma once

namespace tr {

    enum class data_format
    {
        INT8,
        UINT8,
        INT16,
        UINT16,
        INT32,
        UINT32,
        FLOAT16,
        FLOAT32,
        // doubles are not supported in core 3.3. Could support via
        // glVertexAttribLPointer, but would require 4.1 version.
        // FLOAT64,
        FIXED16,
        INT_2_10_10_10_REV,
        UINT_2_10_10_10_REV,
        UINT_11F_10F_10F_REV,
        BGRA,
        MAT4,
        RGBA,
        ARGB,
    };

    enum class primitive
    {
        points,
        lines,
        line_strips,
        line_loops,
        triangles,
        triangle_strips,
        patches,
    };

    // what to clear when rendering.
    enum class buffer_bits
    {
        none    = 0,
        color   = (1 << 0),
        depth   = (1 << 1),
        stencil = (1 << 2),
    };

    static inline buffer_bits operator|(buffer_bits a, buffer_bits b)
    {
        return static_cast<buffer_bits>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
    }

    static inline bool operator&(buffer_bits a, buffer_bits b)
    {
        return static_cast<unsigned>(a) & static_cast<unsigned>(b);
    }

}
