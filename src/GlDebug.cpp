#include <glad/gl.h>
#include <iostream>

namespace
{
    const char* SourceToString(GLenum source)
    {
        const char* result;

        switch (source)
        {
            case GL_DEBUG_SOURCE_API:
                result = "API";
                break;
            case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
                result = "WINDOW_SYSTEM";
                break;
            case GL_DEBUG_SOURCE_SHADER_COMPILER:
                result = "SHADER_COMPILER";
                break;
            case GL_DEBUG_SOURCE_THIRD_PARTY:
                result = "THIRD_PARTY";
                break;
            case GL_DEBUG_SOURCE_APPLICATION:
                result = "APPLICATION";
                break;
            case GL_DEBUG_SOURCE_OTHER:
                result = "OTHER";
                break;
            default:
                result = "?";
                break;
        }

        return result;
    }

    const char* TypeToString(GLenum type)
    {
        const char *result;

        switch (type)
        {
            case GL_DEBUG_TYPE_ERROR:
                result = "ERROR";
                break;
            case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
                result = "DEPRECATED_BEHAVIOR";
                break;
            case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
                result = "UNDEFINED_BEHAVIOR";
                break;
            case GL_DEBUG_TYPE_PORTABILITY:
                result = "PORTABILITY";
                break;
            case GL_DEBUG_TYPE_PERFORMANCE:
                result = "PERFORMANCE";
                break;
            case GL_DEBUG_TYPE_MARKER:
                result = "MARKER";
                break;
            case GL_DEBUG_TYPE_PUSH_GROUP:
                result = "PUSH_GROUP";
                break;
            case GL_DEBUG_TYPE_POP_GROUP:
                result = "POP_GROUP";
                break;
            case GL_DEBUG_TYPE_OTHER:
                result = "OTHER";
                break;
            default:
                result = "?";
                break;
        }

        return result;
    }

    const char* SeverityToString(GLenum severity)
    {
        const char *result;

        switch (severity)
        {
        case GL_DEBUG_SEVERITY_HIGH:
            result = "HIGH";
            break;
        case GL_DEBUG_SEVERITY_MEDIUM:
            result = "MEDIUM";
            break;
        case GL_DEBUG_SEVERITY_LOW:
            result = "LOW";
            break;
        case GL_DEBUG_SEVERITY_NOTIFICATION:
            result = "NOTIFICATION";
            break;
        default:
            result = "?";
            break;
        }

        return result;
    }

    void GLAD_API_PTR GlDebugCallback(GLenum source,
        GLenum type,
        GLuint id,
        GLenum severity,
        GLsizei length,
        const GLchar *message,
        const void *userParam
    ) noexcept
    {
        std::cerr
            << "[GL | "
            << SourceToString(source) << " | "
            << TypeToString(type) << " | "
            << SeverityToString(severity) << " | "
            << "id " << id << "] "
            << message << "\n";

        #ifndef NDEBUG
            if (type == GL_DEBUG_TYPE_ERROR && )
            {
                __debugbreak();
            }
        #endif
    }
}

void EnableGlDebugOutput()
{
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    
    if ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) == 0)
    {
        std::cout << "[GlDebug] No debug context flag set!" << "\n";
        return;
    }

    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(GlDebugCallback, nullptr);

    // Filtre le bruit des messages autre que ceux de mon app
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
    glDebugMessageControl(GL_DEBUG_SOURCE_APPLICATION, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_TRUE);

    // Test message
    glDebugMessageInsert(GL_DEBUG_SOURCE_APPLICATION,
        GL_DEBUG_TYPE_MARKER,
        0,
        GL_DEBUG_SEVERITY_NOTIFICATION,
        -1,
        "Debug output enabled");
}