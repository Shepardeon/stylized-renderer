#pragma once

#define GLFW_INCLUDE_NONE
#include <memory>
#include <GLFW/glfw3.h>

class GlfwContext
{
    public:
    GlfwContext(int width, int height, const char* title);

    GlfwContext(const GlfwContext&) = delete;
    GlfwContext& operator =(const GlfwContext&) = delete;

    _NODISCARD bool IsRunning() const;
    void PollEvents();
    void SwapBuffers();
    void RequestClose();

    _NODISCARD GLFWwindow* Window() const { return m_window.get(); }

    private:
    struct Library
    {
        Library();
        ~Library();
        Library(const Library&) = delete;
        Library& operator =(const Library&) = delete;
    };

    struct WindowDeleter
    {
        void operator()(GLFWwindow *window) const { glfwDestroyWindow(window); }
    };

    Library m_library;
    std::unique_ptr<GLFWwindow, WindowDeleter> m_window;
};
