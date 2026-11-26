#include "platform/Window.hpp"

#include "core/Paths.hpp"
#include "platform/Fonts.hpp"

#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <implot.h>

#include <span>
#include <utility>

namespace gbva::platform
{
namespace
{
constexpr int opengl_major_version = 3;
constexpr int opengl_minor_version = 3;
constexpr const char* glsl_version = "#version 330 core";
constexpr int vsync_swap_interval = 1;
constexpr int minimized_sleep_milliseconds = 10;
constexpr bool install_glfw_callbacks = true;

void ConfigureImGui(float content_scale)
{
    ImGuiIO& imgui_io = ImGui::GetIO();
    imgui_io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    imgui_io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    imgui_io.ConfigDpiScaleFonts = true;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(content_scale);
    style.FontScaleDpi = content_scale;
    AddInterFont(constants::gui_font_size_pixels);
}
}

void Window::GlfwWindowDeleter::operator()(GLFWwindow* glfw_window) const
{
    glfwDestroyWindow(glfw_window);
}

Expected<std::unique_ptr<Window>, std::string> Window::Create(const WindowOptions& options)
{
    auto window = std::make_unique<Window>(CreationKey{});
    const Expected<void, std::string> initialization = window->Initialize(options);
    if (!initialization)
        return Unexpected(initialization.error());
    return window;
}

Window::Window(CreationKey /*creation_key*/)
{
}

Window::~Window()
{
    if (has_opengl_backend)
        ImGui_ImplOpenGL3_Shutdown();
    if (has_glfw_backend)
        ImGui_ImplGlfw_Shutdown();
    if (implot_context != nullptr)
        ImPlot::DestroyContext(implot_context);
    if (imgui_context != nullptr)
        ImGui::DestroyContext(imgui_context);
}

Expected<void, std::string> Window::Initialize(const WindowOptions& options)
{
    if (!glfw_session.IsInitialized())
        return Unexpected(std::string("GLFW could not be initialised"));

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, opengl_major_version);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, opengl_minor_version);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);
    glfw_window.reset(glfwCreateWindow(options.width, options.height, options.title.c_str(), nullptr, nullptr));
    if (!glfw_window)
        return Unexpected(std::string("could not create a window with an OpenGL 3.3 context"));

    glfwMakeContextCurrent(glfw_window.get());
    glfwSwapInterval(vsync_swap_interval);
    glfwSetWindowUserPointer(glfw_window.get(), this);
    glfwSetDropCallback(glfw_window.get(), &Window::HandleDrop);
    return InitializeImGui(options.imgui_ini_path);
}

Expected<void, std::string> Window::InitializeImGui(const std::filesystem::path& ini_path)
{
    IMGUI_CHECKVERSION();
    imgui_context = ImGui::CreateContext();
    implot_context = ImPlot::CreateContext();
    imgui_ini_path = PathToUtf8(ini_path);
    ImGui::GetIO().IniFilename = imgui_ini_path.empty() ? nullptr : imgui_ini_path.c_str();
    ConfigureImGui(ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()));

    has_glfw_backend = ImGui_ImplGlfw_InitForOpenGL(glfw_window.get(), install_glfw_callbacks);
    if (!has_glfw_backend)
        return Unexpected(std::string("the Dear ImGui GLFW backend could not be initialised"));
    has_opengl_backend = ImGui_ImplOpenGL3_Init(glsl_version);
    if (!has_opengl_backend)
        return Unexpected(std::string("the Dear ImGui OpenGL 3 backend could not be initialised"));
    return {};
}

void Window::HandleDrop(GLFWwindow* glfw_window, int path_count, const char** paths)
{
    auto* window = static_cast<Window*>(glfwGetWindowUserPointer(glfw_window));
    if (window == nullptr)
        return;
    for (const char* path : std::span(paths, static_cast<std::size_t>(path_count)))
    {
        window->dropped_paths.push_back(PathFromUtf8(path));
    }
}

bool Window::ShouldClose() const
{
    return glfwWindowShouldClose(glfw_window.get()) == GLFW_TRUE;
}

bool Window::IsMinimized() const
{
    return glfwGetWindowAttrib(glfw_window.get(), GLFW_ICONIFIED) == GLFW_TRUE;
}

void Window::PollEvents()
{
    glfwPollEvents();
}

void Window::WaitBriefly()
{
    ImGui_ImplGlfw_Sleep(minimized_sleep_milliseconds);
}

void Window::BeginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void Window::EndFrame(const ImVec4& clear_color)
{
    ImGui::Render();
    int framebuffer_width = 0;
    int framebuffer_height = 0;
    glfwGetFramebufferSize(glfw_window.get(), &framebuffer_width, &framebuffer_height);
    glViewport(0, 0, framebuffer_width, framebuffer_height);
    glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(glfw_window.get());
}

std::vector<std::filesystem::path> Window::TakeDroppedPaths()
{
    return std::exchange(dropped_paths, {});
}
}
