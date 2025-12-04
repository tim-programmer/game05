cmake_minimum_required(VERSION 3.20)

project(game05)

enable_language(CXX C ASM)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_C_STANDARD 23)

set(BUILD_SHARED_LIBS FALSE)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# XXX future simd
# https://github.com/xtensor-stack/xsimd

#option(PROFILE "Enable profiling w/tracy" ON)
set(PROFILE ON CACHE BOOL "Enable profiling w/tracy" FORCE)

set(FETCHCONTENT_QUIET FALSE)
include(FetchContent)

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

FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.17.0
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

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
    GIT_TAG         master
    GIT_SHALLOW     TRUE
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

set(RMLUI_SVG_PLUGIN ON)
FetchContent_Declare(RmlUi
    GIT_REPOSITORY https://github.com/mikke89/RmlUi.git
    GIT_TAG        6.1
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(RmlUi)

FetchContent_Declare(wren
    GIT_REPOSITORY https://github.com/wren-lang/wren.git
    GIT_TAG        main
    GIT_SHALLOW    TRUE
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
    GIT_TAG         master
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
#FetchContent_MakeAvailable(ImGuiFileDialog)

add_library(ImGuiFileDialog)
target_sources(ImGuiFileDialog PUBLIC 
    ${ImGuiFileDialog_SOURCE_DIR}/ImGuiFileDialog.cpp
    ${ImGuiFileDialog_SOURCE_DIR}/ImGuiFileDialog.h
    ${ImGuiFileDialog_SOURCE_DIR}/ImGuiFileDialogConfig.h
)
target_include_directories(ImGuiFileDialog
    PRIVATE 
       $<$<CXX_COMPILER_ID:MSVC>:${ImGuiFileDialog_SOURCE_DIR}/dirent>
       ${ImGuiFileDialog_SOURCE_DIR}/stb
    PUBLIC 
        ${ImGuiFileDialog_SOURCE_DIR}
)
target_link_libraries(ImGuiFileDialog PRIVATE imgui-lib)

FetchContent_Declare(imgui_node_editor
    GIT_REPOSITORY  https://github.com/tim-programmer/imgui-node-editor
    GIT_TAG         main
    GIT_SHALLOW     TRUE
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


# https://github.com/ValveSoftware/GameNetworkingSockets 

add_executable(${PROJECT_NAME} 
    ${CMAKE_CURRENT_LIST_DIR}/src/main.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/game_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_spellbook.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/debug_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/file_notifier.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_path.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_particles.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/animated_sprite_renderer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/lines.cpp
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
    ${CMAKE_CURRENT_LIST_DIR}/src/file_notifier.h
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.h
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_path.h
    ${CMAKE_CURRENT_LIST_DIR}/src/spell_particles.h
    ${CMAKE_CURRENT_LIST_DIR}/src/animated_sprite_renderer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/lines.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/debug_icons.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/texture_editor.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/ps_editor.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/planet_visualizer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug/mapgen.h

    ${CMAKE_CURRENT_LIST_DIR}/src/CustomFont.h
    #${CMAKE_CURRENT_LIST_DIR}/src/CustomFont.cpp
)

add_subdirectory(core)

add_library(rl STATIC
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/rl_map.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/damage_type.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/items.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/rng.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/dice.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/stats.cpp

    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/combat_intent.h
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/harmable.h
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/inventory.h
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/mana.h
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/resolved_ability.h
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/stamina.h
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/components/stats.h
)
target_include_directories(rl INTERFACE ${CMAKE_CURRENT_LIST_DIR}/src/rl)
target_link_libraries(rl PRIVATE spdlog tr)

# Sanitizers for our targets in Debug (GCC/Clang only)
target_compile_options(rl PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fno-omit-frame-pointer>
)
target_link_options(rl PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
)

# Enable extra compiler warnings and treat them as errors, but just for tr and the main project. 
# If we apply them globally, it might break the build of some dependencies.
target_compile_options(rl PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
)
target_compile_options(${PROJECT_NAME} PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Werror>
)
target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fno-omit-frame-pointer>
)
target_link_options(${PROJECT_NAME} PRIVATE
    $<$<AND:$<CONFIG:Debug>,$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>>:-fsanitize=address,undefined>
)

set(RMLUI_BACKEND_PATH ${RmlUi_SOURCE_DIR}/Backends)
add_library(rmlui_backends INTERFACE)
target_sources(rmlui_backends INTERFACE
	${CMAKE_CURRENT_LIST_DIR}/src/RmlUi_Renderer_GL3.cpp
    ${RMLUI_BACKEND_PATH}/RmlUi_Renderer_VK.cpp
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
    argparse
    GTest::gtest
    spdlog
    flecs::flecs_static
    imgui-lib
    ImGuiFileDialog
    imgui_node_editor
    wren-lib
    # freetype
    lunasvg::lunasvg
    RmlUi::Core
    rmlui_backends
    $<$<BOOL:${PROFILE}>:TracyClient>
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
