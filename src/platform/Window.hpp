#pragma once

#include "core/Expected.hpp"
#include "platform/GlfwSession.hpp"

#include <imgui.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct GLFWwindow;
struct ImPlotContext;

namespace gbva::platform
{
struct WindowOptions
{
    int width = 0;
    int height = 0;
    std::string title;
    std::filesystem::path imgui_ini_path; // empty: the layout is not saved
};

// The GUI window: GLFW window, OpenGL 3.3 context, Dear ImGui and ImPlot contexts and their backends.
class Window
{
    struct CreationKey
    {
        explicit CreationKey() = default;
    };

public:
    static Expected<std::unique_ptr<Window>, std::string> Create(const WindowOptions& options);

    explicit Window(CreationKey creation_key);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;

    bool ShouldClose() const;
    bool IsMinimized() const;
    static void PollEvents();
    static void WaitBriefly();
    static void BeginFrame();
    void EndFrame(const ImVec4& clear_color);
    std::vector<std::filesystem::path> TakeDroppedPaths();

private:
    Expected<void, std::string> Initialize(const WindowOptions& options);
    Expected<void, std::string> InitializeImGui(const std::filesystem::path& ini_path);
    static void HandleDrop(GLFWwindow* glfw_window, int path_count, const char** paths);

    struct GlfwWindowDeleter
    {
        void operator()(GLFWwindow* destroyed_window) const;
    };

    GlfwSession glfw_session;
    std::unique_ptr<GLFWwindow, GlfwWindowDeleter> glfw_window;
    ImGuiContext* imgui_context = nullptr;
    ImPlotContext* implot_context = nullptr;
    bool has_glfw_backend = false;
    bool has_opengl_backend = false;
    std::string imgui_ini_path; // UTF-8, kept alive for Dear ImGui, which only stores the pointer
    std::vector<std::filesystem::path> dropped_paths;
};
}
