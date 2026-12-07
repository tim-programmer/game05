cmake_minimum_required(VERSION 3.20)

project(game05)

enable_language(CXX C ASM)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_C_STANDARD 23)

set(BUILD_SHARED_LIBS FALSE)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# XXX future simd
# https://github.com/xtensor-stack/xsimd

option(PROFILE "Enable profiling w/tracy" ON)
option(GAME05_BUILD_DESKTOP "Build the game and OpenGL integration tests" ON)
option(BUILD_TESTING "Build tests" ON)

set(FETCHCONTENT_QUIET FALSE)
include(FetchContent)

# Build zlib from source (static) so libdwarf (via cpptrace) doesn't depend on a
# system libz.a that may not be installed (e.g. Arch's zlib ships only libz.so).
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(zlib
    GIT_REPOSITORY  https://github.com/madler/zlib.git
    GIT_TAG         v1.3.1
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(zlib)

# libdwarf skips find_package(ZLIB) when a ZLIB::ZLIB target already exists, so
# point one at the zlib built above. It is an imported wrapper, not an ALIAS,
# because libdwarf's install(EXPORT) rejects a dependency on zlibstatic.
# zlibstatic already exports its include dirs.
add_library(ZLIB::ZLIB INTERFACE IMPORTED)
target_link_libraries(ZLIB::ZLIB INTERFACE zlibstatic)

FetchContent_Declare(spdlog
    GIT_REPOSITORY  https://github.com/gabime/spdlog.git
    GIT_TAG         v1.15.3
)
FetchContent_MakeAvailable(spdlog)

FetchContent_Declare(argpase
    GIT_REPOSITORY https://github.com/p-ranav/argparse.git
    GIT_TAG        v3.2
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(argpase)

FetchContent_Declare(flecs
    GIT_REPOSITORY https://github.com/SanderMertens/flecs.git
    GIT_TAG        v4.2.0
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(flecs)

# cpptrace adds a C++20 module file set when the compiler supports it, which the
# Makefiles generator CI uses on Linux rejects. Nothing here imports it.
set(CPPTRACE_DISABLE_CXX_20_MODULES ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    cpptrace
    GIT_REPOSITORY https://github.com/jeremy-rifkin/cpptrace.git
    GIT_TAG        v1.0.4
)
FetchContent_MakeAvailable(cpptrace)

FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.2
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(glm)

# Warnings as errors, plus address and UB sanitizers in Debug with GCC or Clang.
# Use it for every target built from this repo's sources, not for dependencies.
function(game05_target_defaults target)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
        $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined;-fno-omit-frame-pointer>
    )
    target_link_options(${target} PRIVATE
        $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
    )
endfunction()

add_library(rl STATIC
    src/rl/actions.cpp
    src/rl/map_generation.cpp
    src/rl/rl_map.cpp
    src/rl/damage_type.cpp
    src/rl/items.cpp
    src/rl/prefabs.cpp
    src/rl/turn_systems.cpp
    src/rl/components/stats.cpp
    src/rng.cpp
    src/dice.cpp
)
target_include_directories(rl PUBLIC src/rl core/src core/external/include)
target_link_libraries(rl PUBLIC flecs::flecs_static spdlog cpptrace::cpptrace)
game05_target_defaults(rl)

# The scribble tile generator; it needs only glm, so it builds and is tested without the desktop parts.
add_library(tilegen STATIC src/ink.cpp src/lines.cpp src/character.cpp src/monster.cpp)
target_include_directories(tilegen PUBLIC src)
target_link_libraries(tilegen PUBLIC glm::glm)
game05_target_defaults(tilegen)

if(BUILD_TESTING)
    enable_testing()
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.17.0
        GIT_SHALLOW    TRUE
        GIT_PROGRESS   TRUE
    )
    # For Windows: Prevent overriding the parent project's compiler/linker settings
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(gameplay_tests tests/gameplay.cpp tests/sprite_motion.cpp)
    target_include_directories(gameplay_tests PRIVATE src)
    target_link_libraries(gameplay_tests PRIVATE rl glm::glm GTest::gtest_main)
    game05_target_defaults(gameplay_tests)
    add_test(NAME gameplay COMMAND gameplay_tests)
    set_tests_properties(gameplay PROPERTIES TIMEOUT 30)

    add_executable(tile_tests tests/tiles.cpp)
    target_link_libraries(tile_tests PRIVATE tilegen GTest::gtest_main)
    game05_target_defaults(tile_tests)
    add_test(NAME tiles COMMAND tile_tests)
    set_tests_properties(tiles PROPERTIES TIMEOUT 60)

    add_executable(character_tests tests/characters.cpp)
    target_link_libraries(character_tests PRIVATE tilegen GTest::gtest_main)
    game05_target_defaults(character_tests)
    add_test(NAME characters COMMAND character_tests)
    set_tests_properties(characters PROPERTIES TIMEOUT 60)

    add_executable(monster_tests tests/monsters.cpp)
    target_link_libraries(monster_tests PRIVATE tilegen GTest::gtest_main)
    game05_target_defaults(monster_tests)
    add_test(NAME monsters COMMAND monster_tests)
    set_tests_properties(monsters PROPERTIES TIMEOUT 120)
endif()

if(NOT GAME05_BUILD_DESKTOP)
    return()
endif()

FetchContent_Declare(
    magic_enum
    GIT_REPOSITORY  https://github.com/Neargye/magic_enum.git
    GIT_TAG         v0.9.7
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(magic_enum)

FetchContent_Declare (
    tracy
    GIT_REPOSITORY  https://github.com/wolfpld/tracy.git
    GIT_TAG         fdd94f5533e01332f638b6644291241cf17eefb0 # v0.15.0-27
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(tracy)

FetchContent_Declare(lunasvg
    GIT_REPOSITORY  https://github.com/sammycage/lunasvg.git
    GIT_TAG         v3.5.0
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(lunasvg)

# RmlUi's font engine needs FreeType. Build it from source so CI runners and
# Windows need no system package. RmlUi's find_package(Freetype) leaves an
# existing Freetype::Freetype target alone.
foreach(feature ZLIB BZIP2 PNG HARFBUZZ BROTLI)
    set(FT_DISABLE_${feature} ON CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(freetype
    GIT_REPOSITORY  https://gitlab.freedesktop.org/freetype/freetype.git
    GIT_TAG         VER-2-13-3
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(freetype)
add_library(Freetype::Freetype INTERFACE IMPORTED)
target_link_libraries(Freetype::Freetype INTERFACE freetype)

set(RMLUI_SVG_PLUGIN ON)
FetchContent_Declare(RmlUi
    GIT_REPOSITORY https://github.com/mikke89/RmlUi.git
    GIT_TAG        6.1
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(RmlUi)
# The RmlUi 6.1 debugger includes robin_hood.h before the fixed-width integer declarations.
target_precompile_headers(rmlui_debugger PRIVATE <cstdint>)

FetchContent_Declare(wren
    GIT_REPOSITORY https://github.com/wren-lang/wren.git
    GIT_TAG        99d2f0b8fc2686134b32b18166e037639f7e9f2c # 0.4.0-30
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(wren)

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.92.4-docking
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui-lib)
target_sources(imgui-lib PUBLIC 
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.h
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
 )
target_include_directories(imgui-lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp
)
target_link_libraries(imgui-lib PUBLIC SDL3::SDL3-static)

FetchContent_Declare(ImGuiFileDialog
    GIT_REPOSITORY  https://github.com/aiekick/ImGuiFileDialog.git
    GIT_TAG         e76383898501dab0d0fddc23a1ccbfb46105f5cd
)
FetchContent_MakeAvailable(ImGuiFileDialog)
target_include_directories(ImGuiFileDialog PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:${imguifiledialog_SOURCE_DIR}/dirent>
    ${imguifiledialog_SOURCE_DIR}/stb
)
target_link_libraries(ImGuiFileDialog PRIVATE imgui-lib)

FetchContent_Declare(imgui_node_editor
    GIT_REPOSITORY  https://github.com/tim-programmer/imgui-node-editor
    GIT_TAG         376d0020f34bf38b530c728022944d271931b296
    GIT_PROGRESS    TRUE
)
FetchContent_MakeAvailable(imgui_node_editor)
add_library(imgui_node_editor)
target_sources(imgui_node_editor PRIVATE 
    ${imgui_node_editor_SOURCE_DIR}/external/json.hpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_bezier_math.h
    ${imgui_node_editor_SOURCE_DIR}/imgui_bezier_math.inl
    ${imgui_node_editor_SOURCE_DIR}/imgui_canvas.cpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_canvas.h
    ${imgui_node_editor_SOURCE_DIR}/imgui_extra_math.h
    ${imgui_node_editor_SOURCE_DIR}/imgui_extra_math.inl
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor_api.cpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor.cpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor.h
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor_internal.h
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor_internal.inl
)
target_include_directories(imgui_node_editor
    PUBLIC 
        ${imgui_node_editor_SOURCE_DIR}
        ${imgui_node_editor_SOURCE_DIR}/external
)
target_link_libraries(imgui_node_editor PRIVATE imgui-lib)

add_library(wren-lib)
target_sources(wren-lib PRIVATE 
    ${wren_SOURCE_DIR}/src/vm/wren_common.h
    ${wren_SOURCE_DIR}/src/vm/wren_compiler.c
    ${wren_SOURCE_DIR}/src/vm/wren_compiler.h
    ${wren_SOURCE_DIR}/src/vm/wren_core.c
    ${wren_SOURCE_DIR}/src/vm/wren_core.h
    ${wren_SOURCE_DIR}/src/vm/wren_debug.c
    ${wren_SOURCE_DIR}/src/vm/wren_debug.h
    ${wren_SOURCE_DIR}/src/vm/wren_math.h
    ${wren_SOURCE_DIR}/src/vm/wren_opcodes.h
    ${wren_SOURCE_DIR}/src/vm/wren_primitive.c
    ${wren_SOURCE_DIR}/src/vm/wren_primitive.h
    ${wren_SOURCE_DIR}/src/vm/wren_utils.c
    ${wren_SOURCE_DIR}/src/vm/wren_utils.h
    ${wren_SOURCE_DIR}/src/vm/wren_value.c
    ${wren_SOURCE_DIR}/src/vm/wren_value.h
    ${wren_SOURCE_DIR}/src/vm/wren_vm.c
    ${wren_SOURCE_DIR}/src/vm/wren_vm.h
    ${wren_SOURCE_DIR}/src/include/wren.h
    ${wren_SOURCE_DIR}/src/include/wren.hpp
    ${wren_SOURCE_DIR}/src/optional/wren_opt_meta.c
    ${wren_SOURCE_DIR}/src/optional/wren_opt_meta.h
    ${wren_SOURCE_DIR}/src/optional/wren_opt_random.c
    ${wren_SOURCE_DIR}/src/optional/wren_opt_random.h
 )
target_include_directories(wren-lib 
    PRIVATE
        ${wren_SOURCE_DIR}/src/vm
        ${wren_SOURCE_DIR}/src/optional
        ${wren_SOURCE_DIR}/src/include
    INTERFACE
        ${wren_SOURCE_DIR}/src/include
)
include(CheckCCompilerFlag)
check_c_compiler_flag(-Wextra-semi HAVE_EXTRA_SEMI)
check_c_compiler_flag(-Wunused-parameter HAVE_UNUSED_PARAMETER)
if(HAVE_EXTRA_SEMI)
    target_compile_options(wren-lib PRIVATE "-Wno-extra-semi")
endif()
if(HAVE_UNUSED_PARAMETER)
    target_compile_options(wren-lib PRIVATE "-Wno-unused-parameter")
endif()


add_library(wren-prefabs STATIC src/wren_prefabs.cpp)
target_include_directories(wren-prefabs PUBLIC src core/external/include)
target_link_libraries(wren-prefabs PUBLIC wren-lib)
game05_target_defaults(wren-prefabs)

# https://github.com/ValveSoftware/GameNetworkingSockets 

add_executable(${PROJECT_NAME} 
    ${CMAKE_CURRENT_LIST_DIR}/src/main.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/game_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_spellbook.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_path.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_particles.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/animated_sprite_renderer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/debug_icons.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/texture_editor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/ps_editor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/planet_visualizer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/mapgen.cpp

    ${CMAKE_CURRENT_LIST_DIR}/src/game_layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_drag_listener.h
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_spellbook.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug_layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.h
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_path.h
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_particles.h
    ${CMAKE_CURRENT_LIST_DIR}/src/animated_sprite_renderer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/debug_icons.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/texture_editor.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/ps_editor.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/planet_visualizer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/mapgen.h

    ${CMAKE_CURRENT_LIST_DIR}/src/CustomFont.h
    #${CMAKE_CURRENT_LIST_DIR}/src/CustomFont.cpp
)

add_subdirectory(core)

game05_target_defaults(${PROJECT_NAME})

set(RMLUI_BACKEND_PATH ${RmlUi_SOURCE_DIR}/Backends)
add_library(rmlui_backends INTERFACE)
target_sources(rmlui_backends INTERFACE
	${CMAKE_CURRENT_LIST_DIR}/src/RmlUi_Renderer_GL3.cpp
)
target_include_directories(rmlui_backends INTERFACE ${RMLUI_BACKEND_PATH})
target_compile_definitions(rmlui_backends INTERFACE
	RMLUI_NUM_MSAA_SAMPLES=4
	RMLUI_GL3_CUSTOM_LOADER=<glad/gl.h>
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)
target_link_libraries(${PROJECT_NAME} 
    tr
    rl
    tilegen
    argparse
    spdlog
    imgui-lib
    ImGuiFileDialog
    imgui_node_editor
    wren-prefabs
    # freetype
    lunasvg::lunasvg
    RmlUi::Core
    rmlui_backends
    $<$<BOOL:${PROFILE}>:TracyClient>
)

if(WIN32)
    get_target_property(cpptrace_type cpptrace::cpptrace TYPE)
    if(cpptrace_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:cpptrace::cpptrace>
                $<TARGET_FILE_DIR:${PROJECT_NAME}>
        )
    endif()
endif()

if(BUILD_TESTING)
    add_executable(wren_prefab_tests tests/wren_prefabs.cpp)
    target_link_libraries(wren_prefab_tests PRIVATE wren-prefabs GTest::gtest_main)
    game05_target_defaults(wren_prefab_tests)
    add_test(NAME wren_prefabs COMMAND wren_prefab_tests)
    set_tests_properties(wren_prefabs PROPERTIES TIMEOUT 30 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources")

    add_executable(renderer_tests tests/renderer.cpp)
    target_link_libraries(renderer_tests PRIVATE tr SDL3::SDL3-static glm::glm spdlog GTest::gtest)
    game05_target_defaults(renderer_tests)
    add_test(NAME renderer COMMAND renderer_tests)
    # Leak detection is off here: the GL driver and libdbus leak on purpose at exit, and the
    # gameplay tests already cover our own allocations.
    set_tests_properties(renderer PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77 ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
endif()
