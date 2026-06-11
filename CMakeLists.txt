cmake_minimum_required(VERSION 3.21)

project(InstrumentCluster
    VERSION 0.1.0
    DESCRIPTION "Qt 6 / QML instrument cluster driven by a simulated CAN bus over UDP"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network Qml Quick)
qt_standard_project_setup()

# Strict warnings are opt-in per target so they never leak into third-party
# code pulled in via FetchContent.
add_library(cluster_warnings INTERFACE)
if(MSVC)
    target_compile_options(cluster_warnings INTERFACE /W4)
else()
    target_compile_options(cluster_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

include(CTest)

add_subdirectory(src)
add_subdirectory(qml)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
