cmake_minimum_required(VERSION 4.2.3)

project(
  stylized-renderer
  VERSION 1.0.0
  DESCRIPTION "A learning project using Claude as a mentor."
  LANGUAGES C CXX
)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE src CONFIGURE_DEPENDS "*.h" "*.c" "*.cpp")

add_executable(stylized-renderer ${src})

target_include_directories(stylized-renderer
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)