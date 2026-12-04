#pragma once

#include <glad/gl.h>
#include <string>

std::string ReadTextFile(const std::string &path);
GLuint CreateShaderProgram(const std::string &vertPath, const std::string &fragPath);
