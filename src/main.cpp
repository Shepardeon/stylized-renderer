#define GLFW_INCLUDE_NONE
#include <iostream>
#include <glad/gl.h>
#include <GLFW/glfw3.h>

void CB_GlfwErrors(int errorCode, const char* description);

int main(void)
{
    glfwSetErrorCallback(CB_GlfwErrors);

    if (glfwInit() == GLFW_FALSE)
    {
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(1280, 720, "stylized-renderer", nullptr, nullptr);
    
    if (window == nullptr)
    {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    int version = gladLoadGL(glfwGetProcAddress);

    if (version == 0)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    const GLubyte *glVersion = glGetString(GL_VERSION);
    const GLubyte *glRenderer = glGetString(GL_RENDERER);

    std::cout << glVersion << "\n" << glRenderer << "\n";

    glfwSwapInterval(1); // v-sync

    while (glfwWindowShouldClose(window) == GLFW_FALSE)
    {
        glfwPollEvents();

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }

        glClearColor(100.F/255.F, 149.F/255.F, 237.F/255.F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}

void CB_GlfwErrors(int errorCode, const char *description)
{
    std::cerr << errorCode << " " << description << "\n";
}