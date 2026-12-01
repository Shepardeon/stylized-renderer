#include <glad/gl.h>
#include <exception>
#include <iostream>

#include "GlfwContext.h"

int main(void)
{
    try 
    {
        GlfwContext context(1280, 720, "stylized-renderer");

        std::cout << glGetString(GL_VERSION) << "\n" 
                  << glGetString(GL_RENDERER) << "\n";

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