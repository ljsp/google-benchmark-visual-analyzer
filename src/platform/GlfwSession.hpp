#pragma once

namespace gbva::platform
{
// Keeps GLFW initialised while at least one session exists, so the GUI window and an offscreen
// PNG renderer can share it without one terminating GLFW under the other.
class GlfwSession
{
public:
    GlfwSession();
    ~GlfwSession();

    GlfwSession(const GlfwSession&) = delete;
    GlfwSession& operator=(const GlfwSession&) = delete;
    GlfwSession(GlfwSession&&) = delete;
    GlfwSession& operator=(GlfwSession&&) = delete;

    bool IsInitialized() const;

private:
    bool is_initialized = false;
};

// Asks GLFW for an OpenGL 3.3 core profile context in the next window it creates, on every platform.
void HintOpenGl33CoreContext();
}
