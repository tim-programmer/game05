cmake_minimum_required(VERSION 3.20)

project(game05)

enable_language(CXX C ASM)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_C_STANDARD 23)

set(BUILD_SHARED_LIBS FALSE)

find_package(OpenGL REQUIRED)
find_package(Fontconfig REQUIRED)

set(FETCHCONTENT_QUIET FALSE)
include(FetchContent)

FetchContent_Declare(spdlog
    GIT_REPOSITORY  https://github.com/gabime/spdlog.git
    GIT_TAG         v1.15.3
)
FetchContent_MakeAvailable(spdlog)

set(SDL_STATIC ON CACHE INTERNAL "")
set(SDL_SHARED OFF CACHE INTERNAL "")

FetchContent_Declare(
    SDL3 
    GIT_REPOSITORY  https://github.com/libsdl-org/SDL.git
    GIT_TAG         release-3.2.12
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
)

FetchContent_Declare(
    SDL3_ttf
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
    GIT_TAG release-3.2.2
    GIT_SHALLOW TRUE
    GIT_PROGRESS TRUE
)

FetchContent_Declare(
    SDL3_image
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
    GIT_TAG release-3.2.4
    GIT_SHALLOW TRUE
    GIT_PROGRESS TRUE
)

FetchContent_MakeAvailable(SDL3 SDL3_ttf SDL3_image)

FetchContent_Declare(argpase
    GIT_REPOSITORY https://github.com/p-ranav/argparse.git
    GIT_TAG        v3.2
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(argpase)

FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.17.0
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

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

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.9b-docking
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(flecs
    GIT_REPOSITORY https://github.com/SanderMertens/flecs.git
    GIT_TAG        v4.1.0
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(flecs)

include(FetchContent)
FetchContent_Declare(
  cpptrace
  GIT_REPOSITORY https://github.com/jeremy-rifkin/cpptrace.git
  GIT_TAG        v1.0.4
)
FetchContent_MakeAvailable(cpptrace)

find_package(WebP REQUIRED)

add_executable(${PROJECT_NAME} 
    ${CMAKE_CURRENT_LIST_DIR}/src/main.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/app.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/file_notifier.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.cpp
)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/include)

add_library(imgui-lib)
target_sources(imgui-lib PUBLIC 
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
 )
target_include_directories(imgui-lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui-lib PUBLIC SDL3::SDL3)

add_library(tr STATIC
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_camera.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_clip_scope.cpp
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
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/tr_pipeline_factory.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/tr/utf8_decode.cpp
    ${CMAKE_CURRENT_LIST_DIR}/external/src/gl.c
    #${CMAKE_CURRENT_LIST_DIR}/external/src/gles2.c
    
    ${CMAKE_CURRENT_LIST_DIR}/src/ui/user_interface.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui/widget.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui/border_widget.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui/text_widget.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui/skia_instance.cpp

    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_lexer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/css/css_parser.cpp
 )
target_include_directories(tr INTERFACE ${CMAKE_CURRENT_LIST_DIR}/src/tr ${CMAKE_CURRENT_LIST_DIR}/src/ui)
target_include_directories(tr PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/tr ${CMAKE_CURRENT_LIST_DIR}/external/include)
target_link_libraries(tr 
    SDL3::SDL3-static 
    SDL3_image::SDL3_image-static 
    spdlog 
    OpenGL::GL 
    skia 
    png 
    ${WebP_LIBRARIES} 
    jpeg 
    freetype 
    cpptrace::cpptrace 
    Fontconfig::Fontconfig
)

add_library(rl STATIC
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/rl_map.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/rng.cpp
)
target_include_directories(rl INTERFACE ${CMAKE_CURRENT_LIST_DIR}/src/rl)

# Enable extra compiler warnings and treat them as errors, but just for tr and the main project. 
# If we apply them globally, it might break the build of some dependencies.
target_compile_options(tr PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
)
target_compile_options(rl PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
)
target_compile_options(${PROJECT_NAME} PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    #link_directories(${CMAKE_CURRENT_LIST_DIR}/external/libd)
    target_link_directories(tr PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/libd)
    target_link_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/libd)
else()
    #link_directories(${CMAKE_CURRENT_LIST_DIR}/external/lib)
    target_link_directories(tr PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/lib)
    target_link_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/external/lib)
endif()

target_link_libraries(${PROJECT_NAME} 
    tr
    rl
    argparse
    assimp
    GTest::gtest
    spdlog   
    imgui-lib
    glm
    flecs::flecs_static
    SDL3::SDL3-static
)

# Needed for shared library builds on windows:  copy cpptrace.dll to the same directory as the
# executable for your_target
if(WIN32)
  add_custom_command(
    TARGET your_target POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:cpptrace::cpptrace>
    $<TARGET_FILE_DIR:your_target>
  )
endif()

# enable_testing()

# add_test(NAME ${PROJECT_NAME}_test COMMAND ${PROJECT_NAME})

# file(WRITE null.cpp "")
# add_executable(tr_main_test null.cpp)
# target_link_libraries(tr_main_test 
#     -Wl,--whole-archive 
#     tr 
#     -Wl,--no-whole-archive 
#     gtest gtest_main
# )
# add_test(NAME tr_test COMMAND tr_main_test)
