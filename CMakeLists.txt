cmake_minimum_required(VERSION 3.16)

project(sukiventure LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(raylib CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(tinyxml2 CONFIG REQUIRED)

add_executable(sukiventure
    src/main.cc
    src/logic/world.cc
    src/logic/unit.cc
    src/logic/collision.cc
    src/manager/manifest_manifest.cc
    src/manager/world_manager.cc
    src/manager/unit_manager.cc
)

target_include_directories(sukiventure PRIVATE src)
target_link_libraries(sukiventure PRIVATE raylib nlohmann_json::nlohmann_json tinyxml2::tinyxml2)
