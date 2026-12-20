cmake_minimum_required(VERSION 3.21)
project(AuroraIV VERSION 0.3.10 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(IV_BUILD_PLUGIN "Build the Windows x86 ASI" ${WIN32})
option(IV_BUILD_TESTS "Build portable trainer logic tests" ON)
option(IV_BUILD_UI_TESTS "Build headless ImGui dashboard smoke test" OFF)
set(IV_IMGUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui" CACHE PATH "Dear ImGui source directory")
add_library(trainer_core STATIC src/core/trainer.cpp src/core/presets.cpp src/game/catalog.cpp src/lua/lua_control.cpp)
target_include_directories(trainer_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(IV_BUILD_TESTS)
    enable_testing()
    add_executable(trainer_tests tests/trainer_tests.cpp)
    target_link_libraries(trainer_tests PRIVATE trainer_core)
    add_test(NAME trainer_logic COMMAND trainer_tests)
    add_executable(train_motion_tests tests/train_motion_tests.cpp)
    target_link_libraries(train_motion_tests PRIVATE trainer_core)
    add_test(NAME train_motion COMMAND train_motion_tests)
    add_executable(train_driver_neon_tests tests/train_driver_neon_tests.cpp)
    target_link_libraries(train_driver_neon_tests PRIVATE trainer_core)
    add_test(NAME train_driver_neons COMMAND train_driver_neon_tests)
endif()

set(IV_LUA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua-5.4.9" CACHE PATH "Pinned Lua 5.4.9 source directory")
option(IV_BUILD_LUA_TESTS "Build embedded Lua engine tests" ${IV_BUILD_PLUGIN})
if(IV_BUILD_PLUGIN OR IV_BUILD_LUA_TESTS)
    if(NOT EXISTS "${IV_LUA_ROOT}/src/lua.h")
        message(FATAL_ERROR "Missing Lua 5.4.9 sources; run scripts/setup-deps.ps1 or set IV_LUA_ROOT.")
    endif()
    file(STRINGS "${IV_LUA_ROOT}/src/lua.h" IV_LUA_VERSION_LINE REGEX "^[ 	]*#define[ 	]+LUA_VERSION_RELEASE[ 	]+")
    file(STRINGS "${IV_LUA_ROOT}/src/lua.h" IV_LUA_MAJOR_LINE REGEX "^[ 	]*#define[ 	]+LUA_VERSION_MAJOR[ 	]+")
    file(STRINGS "${IV_LUA_ROOT}/src/lua.h" IV_LUA_MINOR_LINE REGEX "^[ 	]*#define[ 	]+LUA_VERSION_MINOR[ 	]+")
    if(NOT IV_LUA_MAJOR_LINE MATCHES "LUA_VERSION_MAJOR[ 	]+\"5\"" OR NOT IV_LUA_MINOR_LINE MATCHES "LUA_VERSION_MINOR[ 	]+\"4\"" OR NOT IV_LUA_VERSION_LINE MATCHES "LUA_VERSION_RELEASE[ 	]+\"9\"")
        message(FATAL_ERROR "Aurora IV pins Lua 5.4.9; supply the matching source release.")
    endif()
    file(GLOB IV_LUA_FILES CONFIGURE_DEPENDS "${IV_LUA_ROOT}/src/*.c")
    list(FILTER IV_LUA_FILES EXCLUDE REGEX "/(lua|luac|onelua)\\.c$")
    add_library(aurora_lua STATIC ${IV_LUA_FILES})
    target_include_directories(aurora_lua PUBLIC "${IV_LUA_ROOT}/src")
    if(UNIX)
        target_link_libraries(aurora_lua PUBLIC m ${CMAKE_DL_LIBS})
    endif()
    add_library(lua_engine STATIC src/lua/lua_engine.cpp)
    target_link_libraries(lua_engine PUBLIC trainer_core aurora_lua)
    if(IV_BUILD_LUA_TESTS)
        enable_testing()
        add_executable(lua_engine_tests tests/lua_engine_tests.cpp)
        target_link_libraries(lua_engine_tests PRIVATE lua_engine)
        add_test(NAME lua_engine COMMAND lua_engine_tests)
    endif()
endif()

if(IV_BUILD_UI_TESTS)
    enable_testing()
    if(NOT EXISTS "${IV_IMGUI_ROOT}/imgui.cpp")
        message(FATAL_ERROR "Set IV_IMGUI_ROOT to the pinned Dear ImGui source directory.")
    endif()
    add_executable(ui_smoke tests/ui_smoke.cpp src/ui/dashboard.cpp src/ui/studio.cpp src/ui/lua_page.cpp src/ui/online.cpp
        "${IV_IMGUI_ROOT}/imgui.cpp" "${IV_IMGUI_ROOT}/imgui_draw.cpp"
        "${IV_IMGUI_ROOT}/imgui_tables.cpp" "${IV_IMGUI_ROOT}/imgui_widgets.cpp")
    target_include_directories(ui_smoke PRIVATE tests/ui_stub "${IV_IMGUI_ROOT}")
    target_link_libraries(ui_smoke PRIVATE trainer_core)
    if(MSVC)
        target_compile_definitions(ui_smoke PRIVATE NOMINMAX)
        target_compile_options(ui_smoke PRIVATE /utf-8 /UNDEBUG)
    else()
        target_compile_options(ui_smoke PRIVATE -UNDEBUG)
    endif()
    add_test(NAME dashboard_ui COMMAND ui_smoke "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fa-solid-900.ttf")
endif()

if(IV_BUILD_PLUGIN)
    if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
        message(FATAL_ERROR "Use Visual Studio 2022 with -A Win32; GTA IV is x86 (32-bit).")
    endif()
    set(IV_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/gtaiv-scripthook-sdk" CACHE PATH "Aru 0.4.0 SDK checkout")
    if(NOT EXISTS "${IV_SDK_ROOT}/ScriptHook/ScriptThread.h" OR NOT EXISTS "${IV_SDK_ROOT}/ScriptHook/Services/D3DHook.h")
        message(FATAL_ERROR "Missing ScriptHook SDK headers. Run scripts/setup-deps.ps1 or set IV_SDK_ROOT.")
    endif()
    if(NOT EXISTS "${IV_IMGUI_ROOT}/imgui.cpp" OR NOT EXISTS "${IV_IMGUI_ROOT}/backends/imgui_impl_dx9.cpp")
        message(FATAL_ERROR "Missing Dear ImGui sources. Run scripts/setup-deps.ps1 or set IV_IMGUI_ROOT.")
    endif()

    # The archive may contain Git LFS placeholders instead of a usable .lib.
    # Generate a Windows x86 import library for the existing C++ exports; no
    # ScriptHook.dll is built, replaced, redistributed, or loaded by our build.
    set(IMPORT_LIB "${CMAKE_CURRENT_BINARY_DIR}/ScriptHook.lib")
    execute_process(COMMAND "${CMAKE_AR}" /nologo /machine:x86 "/def:${CMAKE_CURRENT_SOURCE_DIR}/cmake/ScriptHook.def" "/out:${IMPORT_LIB}"
        RESULT_VARIABLE SH_LIB_RESULT OUTPUT_VARIABLE SH_LIB_OUT ERROR_VARIABLE SH_LIB_ERR)
    if(NOT SH_LIB_RESULT EQUAL 0)
        message(FATAL_ERROR "ScriptHook import library generation failed: ${SH_LIB_OUT} ${SH_LIB_ERR}")
    endif()

    set(IV_ICON_FONT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fa-solid-900.ttf")
    set(IV_ICON_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/aurora_iv_icons_embedded.hpp")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
    add_custom_command(OUTPUT "${IV_ICON_HEADER}"
        COMMAND "${CMAKE_COMMAND}" "-DFONT_FILE=${IV_ICON_FONT}" "-DOUTPUT_FILE=${IV_ICON_HEADER}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_icons.cmake"
        DEPENDS "${IV_ICON_FONT}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_icons.cmake"
        VERBATIM)
    add_custom_target(aurora_iv_icons DEPENDS "${IV_ICON_HEADER}")
    add_library(AuroraIV SHARED
        src/main.cpp src/log.cpp src/game/iv_game.cpp src/game/iv_advanced.cpp src/game/iv_studio.cpp src/ui/menu.cpp src/ui/dashboard.cpp src/ui/studio.cpp src/ui/online.cpp src/ui/lua_page.cpp "${IV_ICON_HEADER}"
        "${IV_IMGUI_ROOT}/imgui.cpp" "${IV_IMGUI_ROOT}/imgui_draw.cpp"
        "${IV_IMGUI_ROOT}/imgui_tables.cpp" "${IV_IMGUI_ROOT}/imgui_widgets.cpp"
        "${IV_IMGUI_ROOT}/backends/imgui_impl_win32.cpp"
        "${IV_IMGUI_ROOT}/backends/imgui_impl_dx9.cpp")
    add_dependencies(AuroraIV aurora_iv_icons)
    target_include_directories(AuroraIV PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
        "${CMAKE_CURRENT_SOURCE_DIR}/src" "${IV_SDK_ROOT}/ScriptHook"
        "${IV_IMGUI_ROOT}" "${IV_IMGUI_ROOT}/backends")
    target_compile_definitions(AuroraIV PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX IMGUI_DISABLE_DEMO_WINDOWS)
    target_compile_options(AuroraIV PRIVATE /W3 /EHsc /GR- /utf-8)
    target_link_libraries(AuroraIV PRIVATE trainer_core lua_engine "${IMPORT_LIB}" d3d9 user32 gdi32 imm32 dwmapi)
    set_target_properties(AuroraIV PROPERTIES PREFIX "" SUFFIX ".asi" OUTPUT_NAME "AuroraIV")
endif()
