cmake_minimum_required(VERSION 3.16)
project(ClosedRGB VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Source files
file(GLOB_RECURSE SOURCES
    src/*.cpp
)

add_executable(ClosedRGB ${SOURCES})

# Include directories
target_include_directories(ClosedRGB PRIVATE
    include
)

# Optional: hidapi (uncomment when you add it)
# find_package(hidapi REQUIRED)
# target_link_libraries(ClosedRGB PRIVATE hidapi::hidapi)
