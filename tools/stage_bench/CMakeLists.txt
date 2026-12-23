# stage_bench: the test game for measuring openSU's stage (see main.cpp). Its own small project:
#   cmake -S tools/stage_bench -B build/stage_bench -G Ninja && cmake --build build/stage_bench
cmake_minimum_required(VERSION 3.20)
project(stage_bench CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)
find_package(Vulkan REQUIRED)
find_program(GLSLC glslc REQUIRED)

set(shader_includes)
foreach(shader fullscreen.vert load.frag load.comp)
  set(out "${CMAKE_CURRENT_BINARY_DIR}/${shader}.inc")
  add_custom_command(
    OUTPUT "${out}"
    COMMAND "${GLSLC}" -O -mfmt=num -o "${out}" "${CMAKE_CURRENT_SOURCE_DIR}/${shader}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${shader}"
    COMMENT "glslc ${shader}")
  list(APPEND shader_includes "${out}")
endforeach()

add_executable(stage_bench main.cpp ${shader_includes})
target_include_directories(stage_bench PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(stage_bench PRIVATE SDL3::SDL3 Vulkan::Vulkan)
