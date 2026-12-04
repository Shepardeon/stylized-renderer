#include <glad/gl.h>
#include <exception>
#include <iostream>
#include <cstddef>

#include "GlfwContext.h"
#include "GlDebug.h"
#include "Shader.h"

struct Vertex
{
    float position[3];
    float color[3];
};

static const Vertex vertices[] =
{
    { .position = { -0.5F, -0.5F, 0.0F }, .color = { 1.0F, 0.0F, 0.0F } },
    { .position = { 0.5F, -0.5F, 0.0F }, .color = { 0.0F, 1.0F, 0.0F } },
    { .position = { 0.0F, 0.5F, 0.0F }, .color = { 0.0F, 0.0F, 1.0F } },
};

int main(void)
{
    try 
    {
        GlfwContext context(1280, 720, "stylized-renderer");
        EnableGlDebugOutput();

        GLuint program = CreateShaderProgram(SHADER_DIR "/triangle.vert", SHADER_DIR "/triangle.frag");

        std::cout << glGetString(GL_VERSION) << "\n" 
                  << glGetString(GL_RENDERER) << "\n";

        GLint flags = 0;
        glGetIntegerv(GL_CONTEXT_FLAGS, &flags);

        std::cout << "Debug context: " 
            << ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) != 0 ? "yes" : "no" ) << "\n";

        GLuint vbo = 0;
        glCreateBuffers(1, &vbo);
        glNamedBufferStorage(vbo, sizeof(vertices), vertices, 0);

        GLuint vao = 0;
        glCreateVertexArrays(1, &vao);

        glVertexArrayVertexBuffer(vao, 0, vbo, 0, sizeof(Vertex));
        glEnableVertexArrayAttrib(vao, 0);
        glVertexArrayAttribFormat(vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, position));
        glVertexArrayAttribBinding(vao, 0, 0);

        glEnableVertexArrayAttrib(vao, 1);
        glVertexArrayAttribFormat(vao, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, color));
        glVertexArrayAttribBinding(vao, 1, 0);

        while (context.IsRunning())
        {
            context.PollEvents();

            if (glfwGetKey(context.Window(), GLFW_KEY_ESCAPE) == GLFW_PRESS)
            {
                context.RequestClose();
            }

            // Cornflower blue <3
            glClearColor(100.F / 255.F, 149.F / 255.F, 237.F / 255.F, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);

            glUseProgram(program);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES, 0, 3);

            context.SwapBuffers();
        }

        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteProgram(program);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
