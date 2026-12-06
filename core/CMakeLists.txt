find_package(OpenGL REQUIRED)

set(SDL_STATIC ON CACHE INTERNAL "")
set(SDL_SHARED OFF CACHE INTERNAL "")

FetchContent_Declare(
    SDL3 
    GIT_REPOSITORY  https://github.com/libsdl-org/SDL.git
    GIT_TAG         release-3.2.12
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(SDL3)


add_library(tr STATIC
    ${CMAKE_CURRENT_LIST_DIR}/src/application.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/application.h
    ${CMAKE_CURRENT_LIST_DIR}/src/layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/events.h
    ${CMAKE_CURRENT_LIST_DIR}/src/signal_queue.h

    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_camera.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_color.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_color_target.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_window.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_texture.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_shader.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_scope.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_framebuffer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_vertex.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_font.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_render.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/resource.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_graphics_api.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/utf8_decode.cpp
    ${CMAKE_CURRENT_LIST_DIR}/external/src/GL/gl.c
    #${CMAKE_CURRENT_LIST_DIR}/external/src/GL/gles2.c

    # renderer headers
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/ez_texture_render.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/geometry.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/resource.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/stb_image.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/stb_image_write.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/stb_rect_pack.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/stb_truetype.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_camera.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_clip_scope.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_color.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_color_target.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_data_format.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_font.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_framebuffer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_graphics_api.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_render.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_scope.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_shader.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_texture.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_uniform.h
    ${CMAKE_CURRENT_LIST_DIR}/src/core_util.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_vertex.h
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_window.h
    ${CMAKE_CURRENT_LIST_DIR}/src/utf8_decode.h

    # Particle system
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/particles/particles.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/particles/particles.h

    ${CMAKE_CURRENT_LIST_DIR}/src/tr/stb_impl.cpp

    ${CMAKE_CURRENT_LIST_DIR}/external/include/FastNoiseLite.h
    ${CMAKE_CURRENT_LIST_DIR}/external/include/glob.hpp
    ${CMAKE_CURRENT_LIST_DIR}/external/include/nlohmann/json.hpp
    ${CMAKE_CURRENT_LIST_DIR}/external/include/toml.hpp
 )

target_include_directories(tr
    PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/src/tr
        ${CMAKE_CURRENT_LIST_DIR}/external/include
    INTERFACE
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/src/tr
        ${CMAKE_CURRENT_LIST_DIR}/external/include
)

target_link_libraries(tr
    PRIVATE
        SDL3::SDL3-static
        spdlog
        OpenGL::GL
        lunasvg::lunasvg
    PUBLIC
        glm::glm
        magic_enum
        cpptrace::cpptrace
)

target_compile_options(tr PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
)
target_compile_options(tr PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fno-omit-frame-pointer>
)
target_link_options(tr PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
)
