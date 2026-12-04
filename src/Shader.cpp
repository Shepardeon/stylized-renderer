#include "Shader.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace
{
    GLuint CompileShader(GLenum type, const std::string &path)
    {
        std::string source = ReadTextFile(path);
        const char* text = source.c_str();

        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &text, nullptr);
        glCompileShader(shader);

        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);

        if (ok == GL_FALSE)
        {
            GLint logLength = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);

            std::string log(logLength, '\0');
            glGetShaderInfoLog(shader, logLength, nullptr, log.data());

            glDeleteShader(shader);
            throw std::runtime_error(path + ":\n" + log);
        }

        return shader;
    }
}

std::string ReadTextFile(const std::string &path)
{
    std::ifstream ifs;
    std::stringstream buffer;
    ifs.open(path);

    if (!ifs)
    {
        throw std::runtime_error("Could not open '" + path + "'");
    }

    buffer << ifs.rdbuf();
    return buffer.str();
}

GLuint CreateShaderProgram(const std::string &vertPath, const std::string &fragPath)
{
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vertPath);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fragPath);
    GLuint program = glCreateProgram();

    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint ok = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);

    glDetachShader(program, vs);
    glDeleteShader(vs);

    glDetachShader(program, fs);
    glDeleteShader(fs);

    if (ok == GL_FALSE)
    {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);

        std::string log(logLength, '\0');
        glGetProgramInfoLog(program, logLength, nullptr, log.data());

        glDeleteProgram(program);
        throw std::runtime_error("Shader program error:\n(" 
            + vertPath + ") (" + fragPath + ")\n" 
            + log);
    }

    return program;
}
