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

# Future dependencies (uncomment as needed)
# find_package(hidapi REQUIRED)
# target_link_libraries(${PROJECT_NAME} PRIVATE hidapi::hidapi)

# Windows-specific notes:
# - SMBus access typically requires admin rights and a library like PawnIO
# - USB devices use hidapi
