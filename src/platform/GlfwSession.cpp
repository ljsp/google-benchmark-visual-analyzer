#include "platform/GlfwSession.hpp"

#include <GLFW/glfw3.h>

#include <format>
#include <iostream>

namespace gbva::platform
{
namespace
{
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
}
