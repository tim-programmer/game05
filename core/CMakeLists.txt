find_package(OpenGL REQUIRED)
#find_package(Fontconfig REQUIRED)
#find_package(WebP REQUIRED)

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

FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        release-1-0-2
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(glm)

FetchContent_Declare(assimp
    GIT_REPOSITORY https://github.com/assimp/assimp.git
    GIT_TAG        v6.0.2
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(assimp)

set(CSS_SOURCES 
    # Entry point for interfacing code.
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css.cpp

    # Tokenization
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_token.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_tokenizer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_tokenizer.h

    # Selectors
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_selectors.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_selectors.cpp

    # Properties
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_property.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_property.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_property_used.h

    # Styles
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_angle.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_color.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_color.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_image.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_gradient.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_length.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_length.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_line_style.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/styles/css_position.h

    # Parsing
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_parser.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_parser.h
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_property_parser.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_property_parser.h
    ${CMAKE_CURRENT_LIST_DIR}/src/xhtml/xhtml_parser.cpp

    # xhtml
    ${CMAKE_CURRENT_LIST_DIR}/src/xhtml/xhtml_document.h
    ${CMAKE_CURRENT_LIST_DIR}/src/xhtml/xhtml_element.h
    ${CMAKE_CURRENT_LIST_DIR}/src/xhtml/xhtml_parser.h
    ${CMAKE_CURRENT_LIST_DIR}/src/xhtml/rapidxml.h
)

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

    # UI code
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/user_interface.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/skia_instance.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/widget.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/button_widget.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/border_widget.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/text_widget.cpp
    # UI headers
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/border_widget.h
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/skia_instance.h
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/text_widget.h
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/user_interface.h
    # ${CMAKE_CURRENT_LIST_DIR}/src/ui/widget.h

    # ${CSS_SOURCES}

    # ${CMAKE_CURRENT_LIST_DIR}/external/include/include/ports/SkFontScanner_FreeType.h
    # ${CMAKE_CURRENT_LIST_DIR}/external/include/include/ports/SkFontMgr_fontconfig.h

    ${CMAKE_CURRENT_LIST_DIR}/src/tr/stb_impl.cpp

    ${CMAKE_CURRENT_LIST_DIR}/external/include/FastNoiseLite.h
    ${CMAKE_CURRENT_LIST_DIR}/external/include/glob.hpp
    ${CMAKE_CURRENT_LIST_DIR}/external/include/json.hpp
    ${CMAKE_CURRENT_LIST_DIR}/external/include/toml.hpp
 )

target_include_directories(tr 
    PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/src/css
        ${CMAKE_CURRENT_LIST_DIR}/src/tr 
        ${CMAKE_CURRENT_LIST_DIR}/external/include 
    INTERFACE 
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/src/tr 
        ${CMAKE_CURRENT_LIST_DIR}/src/ui 
        ${CMAKE_CURRENT_LIST_DIR}/src/css
        ${CMAKE_CURRENT_LIST_DIR}/external/include 
)

target_link_libraries(tr 
    PRIVATE
        SDL3::SDL3-static 
        spdlog 
        OpenGL::GL 
        #skia 
        #png 
        #${WebP_LIBRARIES} 
        #jpeg 
        #freetype 
        lunasvg::lunasvg
        assimp
        glm
        #Fontconfig::Fontconfig
    PUBLIC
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

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_link_directories(tr PUBLIC ${CMAKE_CURRENT_LIST_DIR}/external/libd)
    #target_link_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/libd)
else()
    target_link_directories(tr PUBLIC ${CMAKE_CURRENT_LIST_DIR}/external/lib)
    #target_link_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/lib)
endif()

enable_testing()

# add_executable(core_css_tests 
#     ${CMAKE_CURRENT_LIST_DIR}/src/core_css_tests.cpp
#     ${CMAKE_CURRENT_LIST_DIR}/src/utf8_decode.cpp
#     ${CSS_SOURCES}
# )
# target_include_directories(core_css_tests PUBLIC 
#     ${CMAKE_CURRENT_LIST_DIR}/src
#     ${CMAKE_CURRENT_LIST_DIR}/external/include 
# )
# target_link_libraries(core_css_tests spdlog magic_enum cpptrace::cpptrace gtest)
# add_test(NAME core_css COMMAND core_css_tests)
