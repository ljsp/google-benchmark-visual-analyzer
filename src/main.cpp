#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <implot.h>

#include <concepts>
#include <cstdlib>
#include <format>
#include <iostream>
#include <memory>
#include <utility>

namespace gbva::constants
{
constexpr int initial_window_width = 1280;
constexpr int initial_window_height = 800;
constexpr const char* window_title = "Google Benchmark Visual Analyzer";
constexpr int opengl_major_version = 3;
constexpr int opengl_minor_version = 3;
constexpr const char* glsl_version = "#version 330 core";
constexpr int vsync_swap_interval = 1;
constexpr int minimized_sleep_milliseconds = 10;
constexpr ImVec4 clear_color{0.10F, 0.10F, 0.12F, 1.0F};
}

namespace gbva
{
namespace
{
template<std::invocable Cleanup>
class [[nodiscard]] ScopeGuard
{
public:
    explicit ScopeGuard(Cleanup cleanup)
        : cleanup_function(std::move(cleanup))
    {
    }

    ~ScopeGuard()
    {
        cleanup_function();
    }

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
    ScopeGuard(ScopeGuard&&) = delete;
    ScopeGuard& operator=(ScopeGuard&&) = delete;

private:
    Cleanup cleanup_function;
};

struct GlfwWindowDeleter
{
    void operator()(GLFWwindow* window) const
    {
        glfwDestroyWindow(window);
    }
};

using WindowHandle = std::unique_ptr<GLFWwindow, GlfwWindowDeleter>;

void ReportGlfwError(int error_code, const char* description)
{
    std::cerr << std::format("GLFW error {}: {}\n", error_code, description);
}

WindowHandle CreateMainWindow()
{
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, constants::opengl_major_version);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, constants::opengl_minor_version);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    WindowHandle window(glfwCreateWindow(constants::initial_window_width, constants::initial_window_height,
                                         constants::window_title, nullptr, nullptr));
    if (window)
    {
        glfwMakeContextCurrent(window.get());
        glfwSwapInterval(constants::vsync_swap_interval);
    }
    return window;
}

void ConfigureImGui()
{
    ImGuiIO& imgui_io = ImGui::GetIO();
    imgui_io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    imgui_io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();

    // Keeps text readable on high-DPI monitors; the window itself stays 1280 x 800.
    const float monitor_content_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(monitor_content_scale);
    style.FontScaleDpi = monitor_content_scale;
}

void BuildFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::DockSpaceOverViewport();
    ImGui::ShowDemoWindow();
    ImPlot::ShowDemoWindow();

    ImGui::Render();
}

void PresentFrame(GLFWwindow& window)
{
    int framebuffer_width = 0;
    int framebuffer_height = 0;
    glfwGetFramebufferSize(&window, &framebuffer_width, &framebuffer_height);
    glViewport(0, 0, framebuffer_width, framebuffer_height);

    constexpr ImVec4 clear_color = constants::clear_color;
    glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(&window);
}

void RunMainLoop(GLFWwindow& window)
{
    while (glfwWindowShouldClose(&window) == GLFW_FALSE)
    {
        glfwPollEvents();

        // A minimized window has an empty framebuffer: wait instead of rendering in a busy loop.
        if (glfwGetWindowAttrib(&window, GLFW_ICONIFIED) == GLFW_TRUE)
        {
            ImGui_ImplGlfw_Sleep(constants::minimized_sleep_milliseconds);
            continue;
        }

        BuildFrame();
        PresentFrame(window);
    }
}

// Each ScopeGuard undoes one initialisation step; they run in reverse order of declaration.
int RunApplication()
{
    glfwSetErrorCallback(ReportGlfwError);
    if (glfwInit() == GLFW_FALSE)
        return EXIT_FAILURE;
    const ScopeGuard terminate_glfw([] { glfwTerminate(); });

    const WindowHandle window = CreateMainWindow();
    if (!window)
        return EXIT_FAILURE;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    const ScopeGuard destroy_imgui_context([] { ImGui::DestroyContext(); });
    ImPlot::CreateContext();
    const ScopeGuard destroy_implot_context([] { ImPlot::DestroyContext(); });
    ConfigureImGui();

    constexpr bool install_glfw_callbacks = true;
    if (!ImGui_ImplGlfw_InitForOpenGL(window.get(), install_glfw_callbacks))
        return EXIT_FAILURE;
    const ScopeGuard shutdown_glfw_backend([] { ImGui_ImplGlfw_Shutdown(); });

    if (!ImGui_ImplOpenGL3_Init(constants::glsl_version))
        return EXIT_FAILURE;
    const ScopeGuard shutdown_opengl_backend([] { ImGui_ImplOpenGL3_Shutdown(); });

    RunMainLoop(*window);
    return EXIT_SUCCESS;
}
}
}

int main()
{
    return gbva::RunApplication();
}
