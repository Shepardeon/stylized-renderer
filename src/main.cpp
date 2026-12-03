#include <glad/gl.h>
#include <exception>
#include <iostream>

#include "GlfwContext.h"
#include "GlDebug.h"
#include "Shader.h"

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

        GLuint vao = 0;
        glCreateVertexArrays(1, &vao);
        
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
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }

    return 0;
}