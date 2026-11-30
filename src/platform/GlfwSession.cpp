#include "platform/GlfwSession.hpp"

#include <GLFW/glfw3.h>

#include <format>
#include <iostream>

namespace gbva::platform
{
namespace
{
constexpr int opengl_major_version = 3;
constexpr int opengl_minor_version = 3;

int active_session_count = 0;

void ReportGlfwError(int error_code, const char* description)
{
    std::cerr << std::format("GLFW error {}: {}\n", error_code, description);
}
}

GlfwSession::GlfwSession()
{
    if (active_session_count == 0)
    {
        glfwSetErrorCallback(ReportGlfwError);
        if (glfwInit() == GLFW_FALSE)
            return;
    }
    ++active_session_count;
    is_initialized = true;
}

GlfwSession::~GlfwSession()
{
    if (!is_initialized)
        return;
    --active_session_count;
    if (active_session_count == 0)
        glfwTerminate();
}

bool GlfwSession::IsInitialized() const
{
    return is_initialized;
}

void HintOpenGl33CoreContext()
{
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, opengl_major_version);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, opengl_minor_version);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(__APPLE__)
    // macOS creates a core profile context only when it is forward-compatible.
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
}
}
