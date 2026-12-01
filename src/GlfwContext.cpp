#include "GlfwContext.h"

#include <glad/gl.h>
#include <iostream>
#include <stdexcept>

namespace
{
    void OnGlfwError(int errorCode, const char* description)
    {
        std::cerr << "[GLFW" << errorCode << "] " << description << "\n";
    }
}

GlfwContext::Library::Library()
{
    glfwSetErrorCallback(OnGlfwError);

    if (glfwInit() == GLFW_FALSE)
    {
        // Évite d'appeler le destructeur avec glfwTerminate si l'init
        // a échoué
        throw std::runtime_error("glfwInit failed");
    }
}

GlfwContext::Library::~Library()
{
    glfwTerminate();
}

GlfwContext::GlfwContext(int width, int height, const char* title)
{
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    #ifndef NDEBUG
        glfwWindowHint(GLFW_CONTEXT_DEBUG, GLFW_TRUE);
    #endif

    m_window.reset(glfwCreateWindow(width, height, title, nullptr, nullptr));
    if (!m_window)
    {
        throw std::runtime_error("glfwCreateWindow failed");
    }

    glfwMakeContextCurrent(m_window.get());

    if (gladLoadGL(glfwGetProcAddress) == 0)
    {
        throw std::runtime_error("gladLoadGL failed");
    }

    glfwSwapInterval(1); // v-sync
}

bool GlfwContext::IsRunning() const
{
    return glfwWindowShouldClose(m_window.get()) == GLFW_FALSE;
}

void GlfwContext::PollEvents()
{
    glfwPollEvents();
}

void GlfwContext::SwapBuffers()
{
    glfwSwapBuffers(m_window.get());
}

void GlfwContext::RequestClose()
{
    glfwSetWindowShouldClose(m_window.get(), GLFW_TRUE);
}
