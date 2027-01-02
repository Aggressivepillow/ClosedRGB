cmake_minimum_required(VERSION 3.16)
project(ClosedRGB VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
enable_testing()

# Build third-party libraries (hidapi, glfw, gtest) statically so the
# executables run without extra DLLs next to them.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries")

# Same for the Visual C++ runtime, which a fresh Windows PC does not have. The
# policy default makes the fetched libraries follow this setting too.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

option(BUILD_GUI "Build the ImGui GUI" ON)
option(BUILD_TESTS "Build automated tests" ON)
option(BUILD_TOOLS "Build hid_probe (needs hidapi)" ON)
# On Windows hidapi is rarely installed, so fetch and build it by default.
if(WIN32)
    set(_fetch_hidapi_default ON)
else()
    set(_fetch_hidapi_default OFF)
endif()
option(FETCH_HIDAPI "Download and build hidapi if it is not installed" ${_fetch_hidapi_default})

# Third-party sources are pinned to the commit behind each release tag, so a
# moved tag cannot change what gets built.
#   imgui v1.91.0, glfw 3.4, googletest v1.15.2, hidapi 0.16.0

#-----------------------------------------------------------#
# hidapi (optional): USB HID device detection
#-----------------------------------------------------------#
find_package(hidapi QUIET)
if(NOT TARGET hidapi::hidapi)
    # Linux distro packages (libhidapi-dev) ship pkg-config files, not CMake ones.
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        pkg_check_modules(HIDAPI_PC QUIET IMPORTED_TARGET hidapi-hidraw)
        if(NOT HIDAPI_PC_FOUND)
            pkg_check_modules(HIDAPI_PC QUIET IMPORTED_TARGET hidapi)
        endif()
        if(HIDAPI_PC_FOUND)
            add_library(hidapi::hidapi INTERFACE IMPORTED)
            set_property(TARGET hidapi::hidapi PROPERTY INTERFACE_LINK_LIBRARIES PkgConfig::HIDAPI_PC)
        endif()
    endif()
endif()
if(NOT TARGET hidapi::hidapi AND FETCH_HIDAPI)
    set(HIDAPI_BUILD_HIDTEST OFF CACHE BOOL "" FORCE)
    set(HIDAPI_WITH_LIBUSB OFF CACHE BOOL "" FORCE)
    set(HIDAPI_INSTALL_TARGETS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        hidapi
        GIT_REPOSITORY https://github.com/libusb/hidapi.git
        GIT_TAG 750c87abb03282a237297052b84522e6bb3c0616 # hidapi-0.16.0
    )
    FetchContent_MakeAvailable(hidapi)
endif()

if(TARGET hidapi::hidapi)
    set(CLOSEDRGB_HAVE_HIDAPI ON)
    message(STATUS "hidapi available: USB device detection enabled")
else()
    set(CLOSEDRGB_HAVE_HIDAPI OFF)
    message(STATUS "hidapi not found: USB devices will be simulated (optional)")
endif()

#-----------------------------------------------------------#
# Core library (shared between CLI, GUI, and tests)
#-----------------------------------------------------------#
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)
# main.cpp, the GUI and the ImGui theme are not part of the core library
list(FILTER CORE_SOURCES EXCLUDE REGEX ".*/main\\.cpp$")
list(FILTER CORE_SOURCES EXCLUDE REGEX ".*/gui/.*")
list(FILTER CORE_SOURCES EXCLUDE REGEX ".*/Theme\\.cpp$")

add_library(ClosedRGB_Core STATIC ${CORE_SOURCES})
target_include_directories(ClosedRGB_Core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
if(CLOSEDRGB_HAVE_HIDAPI)
    target_link_libraries(ClosedRGB_Core PUBLIC hidapi::hidapi)
    target_compile_definitions(ClosedRGB_Core PUBLIC HAVE_HIDAPI)
endif()
if(WIN32)
    # Ryujin picture stream (WinUSB bulk endpoint).
    target_link_libraries(ClosedRGB_Core PUBLIC winusb setupapi pdh)
endif()
if(MSVC)
    target_compile_options(ClosedRGB_Core PRIVATE /W4 /utf-8)
    target_compile_definitions(ClosedRGB_Core PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(ClosedRGB_Core PRIVATE -Wall -Wextra)
endif()

# Windows: the program icon, drawn by the same code as the tray icon.
if(WIN32)
    add_executable(make_icon tools/make_icon.cpp)
    target_include_directories(make_icon PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    set(CLOSEDRGB_ICON ${CMAKE_CURRENT_BINARY_DIR}/closedrgb.ico)
    add_custom_command(OUTPUT ${CLOSEDRGB_ICON}
        COMMAND make_icon ${CLOSEDRGB_ICON}
        DEPENDS make_icon
        VERBATIM)
    add_custom_target(ClosedRGB_Icon DEPENDS ${CLOSEDRGB_ICON})
endif()

# Windows: the program icon, and the publisher, product and version details
# shown in the exe's Properties.
function(closedrgb_add_version_info target description)
    if(WIN32)
        set(RC_TARGET ${target})
        set(RC_DESCRIPTION "${description}")
        set(rc ${CMAKE_CURRENT_BINARY_DIR}/${target}_version.rc)
        configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/version.rc.in ${rc} @ONLY)
        set_source_files_properties(${rc} PROPERTIES OBJECT_DEPENDS ${CLOSEDRGB_ICON})
        target_sources(${target} PRIVATE ${rc})
        add_dependencies(${target} ClosedRGB_Icon)
    endif()
endfunction()

#-----------------------------------------------------------#
# CLI executable
#-----------------------------------------------------------#
add_executable(ClosedRGB_CLI src/main.cpp)
target_link_libraries(ClosedRGB_CLI PRIVATE ClosedRGB_Core)
closedrgb_add_version_info(ClosedRGB_CLI "ClosedRGB command line")
if(WIN32)
    # PawnIO's signed modules (LGPL-2.1), loaded from next to the exe:
    # SmbusPIIX4.bin (PawnIO.Modules 0.2.11, via OpenRGB) for the RAM, and
    # AMDFamily17.bin (via LibreHardwareMonitorLib) for the CPU temperature.
    add_custom_command(TARGET ClosedRGB_CLI POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/PawnIO/SmbusPIIX4.bin
            $<TARGET_FILE_DIR:ClosedRGB_CLI>/SmbusPIIX4.bin
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/PawnIO/AMDFamily17.bin
            $<TARGET_FILE_DIR:ClosedRGB_CLI>/AMDFamily17.bin)
endif()

# Windows: the same program without a console window, always in background
# mode. Started at login by tools/install_startup.ps1.
if(WIN32)
    add_executable(ClosedRGB_Background WIN32 src/main.cpp)
    target_link_libraries(ClosedRGB_Background PRIVATE ClosedRGB_Core)
    closedrgb_add_version_info(ClosedRGB_Background "ClosedRGB background lighting")
    target_compile_definitions(ClosedRGB_Background PRIVATE CLOSEDRGB_BACKGROUND_EXE)
    # RAM lighting at login uses the same PawnIO module.
    add_custom_command(TARGET ClosedRGB_Background POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/PawnIO/SmbusPIIX4.bin
            $<TARGET_FILE_DIR:ClosedRGB_Background>/SmbusPIIX4.bin
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/PawnIO/AMDFamily17.bin
            $<TARGET_FILE_DIR:ClosedRGB_Background>/AMDFamily17.bin)
    if(MSVC)
        target_link_options(ClosedRGB_Background PRIVATE /ENTRY:mainCRTStartup)
    endif()
endif()

#-----------------------------------------------------------#
# GUI executable (ImGui-based)
#-----------------------------------------------------------#
if(BUILD_GUI)
    find_package(OpenGL REQUIRED)

    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG 8199457a7d9e453f8d3d9cadc14683fb54a858b5 # v1.91.0
    )
    FetchContent_MakeAvailable(imgui)

    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    # X11 only on Linux: avoids needing the Wayland toolchain to build.
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 7b6aead9fb88b3623e3b3725ebb42670cbe4c579 # 3.4
    )
    FetchContent_MakeAvailable(glfw)

    add_executable(ClosedRGB_GUI
        src/gui/main_gui.cpp
        src/Theme.cpp
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )

    target_include_directories(ClosedRGB_GUI PRIVATE
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )

    target_link_libraries(ClosedRGB_GUI PRIVATE
        ClosedRGB_Core
        glfw
        OpenGL::GL
    )
    closedrgb_add_version_info(ClosedRGB_GUI "ClosedRGB")

    if(WIN32)
        # Windows GUI app: no console window.
        set_target_properties(ClosedRGB_GUI PROPERTIES WIN32_EXECUTABLE ON)
        if(MSVC)
            target_link_options(ClosedRGB_GUI PRIVATE /ENTRY:mainCRTStartup)
        endif()
    endif()
endif()

#-----------------------------------------------------------#
# Tools
#-----------------------------------------------------------#
if(BUILD_TOOLS AND CLOSEDRGB_HAVE_HIDAPI)
    add_executable(hid_probe tools/hid_probe.cpp)
    target_link_libraries(hid_probe PRIVATE hidapi::hidapi)
endif()

#-----------------------------------------------------------#
# Tests
#-----------------------------------------------------------#
if(BUILD_TESTS)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG b514bdc898e2951020cbdca1304b75f5950d1f59 # v1.15.2
    )
    FetchContent_MakeAvailable(googletest)

    add_executable(ClosedRGB_Tests
        tests/test_color.cpp
        tests/test_devicemanager.cpp
        tests/test_config.cpp
        tests/test_effects.cpp
        tests/test_effectengine.cpp
        tests/test_profile.cpp
        tests/test_commander_core_xt.cpp
        tests/test_gigabyte_it5711.cpp
        tests/test_ram_scan.cpp
        tests/test_ene_controller.cpp
        tests/test_ram_lighting.cpp
        tests/test_ryujin.cpp
        tests/test_tray_art.cpp
        tests/test_gamelink.cpp
        tests/test_statuslink.cpp
    )
    target_link_libraries(ClosedRGB_Tests PRIVATE
        ClosedRGB_Core
        GTest::gtest_main
    )
    include(GoogleTest)
    # Run tests in the build folder with an isolated settings folder so they
    # never touch real user settings.
    gtest_discover_tests(ClosedRGB_Tests
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        PROPERTIES ENVIRONMENT "CLOSEDRGB_CONFIG_DIR=${CMAKE_CURRENT_BINARY_DIR}/test_settings"
    )
endif()
