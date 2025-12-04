#pragma once

#include <glad/gl.h>

namespace tr {
    namespace gl {

        struct glapi 
        {
            mutable bool m_depth_test_enabled{ false };
        };

        GLenum primitive_to_gl(primitive p);
        GLenum data_format_to_gl(data_format t);
        std::string gl_error_to_string(GLenum err);
    } // namespace gl
} // namespace tr
