cmake_minimum_required(VERSION 4.2)

project(stylized-renderer LANGUAGES C CXX)

add_executable(stylized-renderer
  src/main.cpp
)

target_compile_features(stylized-renderer PRIVATE cxx_std_20)