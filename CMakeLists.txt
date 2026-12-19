cmake_minimum_required(VERSION 3.16)
project(ClosedRGB VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

#-----------------------------------------------------------#
# Core library (shared between CLI, GUI, and tests)
#-----------------------------------------------------------#
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)
# Exclude main.cpp from the library
list(FILTER CORE_SOURCES EXCLUDE REGEX ".*main\\.cpp$")

add_library(ClosedRGB_Core STATIC ${CORE_SOURCES})
target_include_directories(ClosedRGB_Core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

#-----------------------------------------------------------#
# CLI executable
#-----------------------------------------------------------#
add_executable(ClosedRGB_CLI src/main.cpp)
target_link_libraries(ClosedRGB_CLI PRIVATE ClosedRGB_Core)

#-----------------------------------------------------------#
# GUI executable (ImGui-based)
#-----------------------------------------------------------#
option(BUILD_GUI "Build the ImGui GUI" ON)
if(BUILD_GUI)
    # Dear ImGui (fetch if not present)
    include(FetchContent)
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.91.0
    )
    FetchContent_MakeAvailable(imgui)

    # Simple backend using GLFW + OpenGL (common lightweight combo)
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
    )
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(glfw)

    add_executable(ClosedRGB_GUI
        src/gui/main_gui.cpp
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
        # OpenGL is usually available on Windows without extra linking
    )

    if(WIN32)
        target_link_libraries(ClosedRGB_GUI PRIVATE opengl32)
    endif()
endif()

#-----------------------------------------------------------#
# Tests
#-----------------------------------------------------------#
option(BUILD_TESTS "Build automated tests" ON)
if(BUILD_TESTS)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(ClosedRGB_Tests
        tests/test_color.cpp
        tests/test_devicemanager.cpp
    )
    target_link_libraries(ClosedRGB_Tests PRIVATE
        ClosedRGB_Core
        GTest::gtest_main
    )
    include(GoogleTest)
    gtest_discover_tests(ClosedRGB_Tests)
endif()

#-----------------------------------------------------------#
# hidapi (optional)
#-----------------------------------------------------------#
find_package(hidapi QUIET)
if(hidapi_FOUND)
    target_link_libraries(ClosedRGB_Core PUBLIC hidapi::hidapi)
    target_compile_definitions(ClosedRGB_Core PUBLIC HAVE_HIDAPI)
    message(STATUS "hidapi found — USB device support enabled")
else()
    message(STATUS "hidapi not found — USB device support disabled (optional)")
endif()
