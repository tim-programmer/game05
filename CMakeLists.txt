cmake_minimum_required(VERSION 3.20)

project(game05)

enable_language(CXX C ASM)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_C_STANDARD 23)

set(BUILD_SHARED_LIBS FALSE)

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

FetchContent_Declare(wren
    GIT_REPOSITORY https://github.com/wren-lang/wren.git
    GIT_TAG        main
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(wren)

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.92.3-docking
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
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
 )
target_include_directories(imgui-lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui-lib PUBLIC SDL3::SDL3-static)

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
    ${CMAKE_CURRENT_LIST_DIR}/src/debug_layer.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/file_notifier.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.cpp

    ${CMAKE_CURRENT_LIST_DIR}/src/game_layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/ui_layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/debug_layer.h
    ${CMAKE_CURRENT_LIST_DIR}/src/file_notifier.h
    ${CMAKE_CURRENT_LIST_DIR}/src/map_render.h
)

add_subdirectory(core)

add_library(rl STATIC
    ${CMAKE_CURRENT_LIST_DIR}/src/rl/rl_map.cpp
    ${CMAKE_CURRENT_LIST_DIR}/src/rng.cpp
)
target_include_directories(rl INTERFACE ${CMAKE_CURRENT_LIST_DIR}/src/rl)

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

target_link_libraries(${PROJECT_NAME} 
    tr
    rl
    argparse
    GTest::gtest
    spdlog
    flecs::flecs_static
    imgui-lib
    wren-lib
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
