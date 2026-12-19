cmake_minimum_required(VERSION 3.16)
project(ClosedRGB VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Sources
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

add_executable(${PROJECT_NAME} ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

#-----------------------------------------------------------#
# hidapi (optional, for USB RGB devices)
#-----------------------------------------------------------#
# On Windows: install via vcpkg (vcpkg install hidapi) or download from
# https://github.com/libusb/hidapi
# On Linux:   sudo apt install libhidapi-dev
find_package(hidapi QUIET)
if(hidapi_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE hidapi::hidapi)
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAVE_HIDAPI)
    message(STATUS "hidapi found — USB device support enabled")
else()
    message(STATUS "hidapi not found — USB device support disabled (optional)")
endif()

#-----------------------------------------------------------#
# Windows SMBus notes
#-----------------------------------------------------------#
# RGB RAM and many motherboard controllers require SMBus/I2C access.
# On Windows this typically means:
#   - Running as Administrator
#   - Using PawnIO (see dependencies/README.md)
# Linux uses the i2c-dev kernel module.
