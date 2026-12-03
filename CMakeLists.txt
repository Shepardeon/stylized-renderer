cmake_minimum_required(VERSION 4.2)

project(stylized-renderer LANGUAGES C CXX)

include(FetchContent)

set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)

FetchContent_Declare(glfw
  GIT_REPOSITORY  https://github.com/glfw/glfw.git
  GIT_TAG         3.4
  GIT_SHALLOW     TRUE
)

FetchContent_MakeAvailable(glfw)

add_library(glad STATIC external/glad/src/gl.c)
target_include_directories(glad PUBLIC external/glad/include)

add_executable(stylized-renderer
src/main.cpp
src/GlfwContext.cpp src/GlfwContext.h
src/GlDebug.cpp src/GlDebug.h
src/Shader.cpp src/Shader.h
)

target_link_libraries(stylized-renderer PRIVATE glfw glad)
target_compile_features(stylized-renderer PRIVATE cxx_std_20)
target_compile_definitions(stylized-renderer PRIVATE
    SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)