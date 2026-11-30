#include "platform/OffscreenTarget.hpp"

#include "core/Paths.hpp"

// APIENTRY is the calling convention of OpenGL functions. windows.h defines it before GLFW includes gl.h;
// elsewhere gl.h may leave it undefined, and every function uses the default convention.
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <GLFW/glfw3.h>

#if !defined(APIENTRY)
#define APIENTRY
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include <stb_image_write.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <system_error>

namespace gbva::platform
{
namespace
{
// OpenGL 3.0 framebuffer objects; opengl32.dll exports only OpenGL 1.1, so these are loaded at run time.
namespace gl_constants
{
constexpr GLenum framebuffer = 0x8D40;
constexpr GLenum renderbuffer = 0x8D41;
constexpr GLenum rgba8 = 0x8058;
constexpr GLenum color_attachment0 = 0x8CE0;
constexpr GLenum framebuffer_complete = 0x8CD5;
}

using GenObjectsFunction = void(APIENTRY*)(GLsizei, GLuint*);
using DeleteObjectsFunction = void(APIENTRY*)(GLsizei, const GLuint*);
using BindObjectFunction = void(APIENTRY*)(GLenum, GLuint);
using RenderbufferStorageFunction = void(APIENTRY*)(GLenum, GLenum, GLsizei, GLsizei);
using FramebufferRenderbufferFunction = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint);
using CheckFramebufferStatusFunction = GLenum(APIENTRY*)(GLenum);

struct FramebufferFunctions
{
    GenObjectsFunction gen_framebuffers = nullptr;
    DeleteObjectsFunction delete_framebuffers = nullptr;
    BindObjectFunction bind_framebuffer = nullptr;
    GenObjectsFunction gen_renderbuffers = nullptr;
    DeleteObjectsFunction delete_renderbuffers = nullptr;
    BindObjectFunction bind_renderbuffer = nullptr;
    RenderbufferStorageFunction renderbuffer_storage = nullptr;
    FramebufferRenderbufferFunction framebuffer_renderbuffer = nullptr;
    CheckFramebufferStatusFunction check_framebuffer_status = nullptr;

    bool IsComplete() const
    {
        return gen_framebuffers != nullptr && delete_framebuffers != nullptr && bind_framebuffer != nullptr &&
               gen_renderbuffers != nullptr && delete_renderbuffers != nullptr && bind_renderbuffer != nullptr &&
               renderbuffer_storage != nullptr && framebuffer_renderbuffer != nullptr &&
               check_framebuffer_status != nullptr;
    }
};

template<class Function>
Function LoadFunction(const char* name)
{
    return reinterpret_cast<Function>(glfwGetProcAddress(name));
}

FramebufferFunctions LoadFramebufferFunctions()
{
    FramebufferFunctions functions;
    functions.gen_framebuffers = LoadFunction<GenObjectsFunction>("glGenFramebuffers");
    functions.delete_framebuffers = LoadFunction<DeleteObjectsFunction>("glDeleteFramebuffers");
    functions.bind_framebuffer = LoadFunction<BindObjectFunction>("glBindFramebuffer");
    functions.gen_renderbuffers = LoadFunction<GenObjectsFunction>("glGenRenderbuffers");
    functions.delete_renderbuffers = LoadFunction<DeleteObjectsFunction>("glDeleteRenderbuffers");
    functions.bind_renderbuffer = LoadFunction<BindObjectFunction>("glBindRenderbuffer");
    functions.renderbuffer_storage = LoadFunction<RenderbufferStorageFunction>("glRenderbufferStorage");
    functions.framebuffer_renderbuffer = LoadFunction<FramebufferRenderbufferFunction>("glFramebufferRenderbuffer");
    functions.check_framebuffer_status = LoadFunction<CheckFramebufferStatusFunction>("glCheckFramebufferStatus");
    return functions;
}

constexpr int hidden_window_size = 64;
constexpr int bytes_per_pixel = 4;
constexpr std::size_t alpha_offset = 3;
constexpr int channel_maximum = 255;

void AppendToBuffer(void* context, void* data, int size)
{
    auto* buffer = static_cast<std::vector<std::uint8_t>*>(context);
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    buffer->insert(buffer->end(), bytes, bytes + size);
}

std::vector<std::uint8_t> Unpremultiply(std::span<const std::uint8_t> rgba_pixels)
{
    std::vector<std::uint8_t> pixels(rgba_pixels.begin(), rgba_pixels.end());
    for (std::size_t i = 0; i + alpha_offset < pixels.size(); i += bytes_per_pixel)
    {
        const int alpha = pixels[i + alpha_offset];
        if (alpha == 0 || alpha == channel_maximum)
            continue;
        for (std::size_t channel = 0; channel < alpha_offset; ++channel)
        {
            pixels[i + channel] =
                static_cast<std::uint8_t>(std::min(pixels[i + channel] * channel_maximum / alpha, channel_maximum));
        }
    }
    return pixels;
}
}

void OffscreenContext::GlfwWindowDeleter::operator()(GLFWwindow* glfw_window) const
{
    glfwDestroyWindow(glfw_window);
}

OffscreenContext::OffscreenContext(CreationKey /*creation_key*/)
{
}

OffscreenContext::~OffscreenContext() = default;

Expected<std::unique_ptr<OffscreenContext>, std::string> OffscreenContext::Acquire()
{
    auto context = std::make_unique<OffscreenContext>(CreationKey{});
    // Without a display (a Linux server, a CI runner), GLFW itself cannot start.
    if (!context->glfw_session.IsInitialized())
        return Unexpected(std::string("no OpenGL context is available for PNG rendering: GLFW could not start"));
    if (glfwGetCurrentContext() != nullptr)
        return context;

    HintOpenGl33CoreContext();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    context->hidden_window.reset(glfwCreateWindow(hidden_window_size, hidden_window_size, "gbva", nullptr, nullptr));
    if (!context->hidden_window)
        return Unexpected(std::string("no OpenGL 3.3 context is available for PNG rendering"));
    glfwMakeContextCurrent(context->hidden_window.get());
    return context;
}

OffscreenTarget::OffscreenTarget(CreationKey /*creation_key*/, int width, int height)
    : width_pixels(width)
    , height_pixels(height)
{
}

Expected<std::unique_ptr<OffscreenTarget>, std::string> OffscreenTarget::Create(int width, int height)
{
    const FramebufferFunctions functions = LoadFramebufferFunctions();
    if (!functions.IsComplete())
        return Unexpected(std::string("the OpenGL context has no framebuffer objects"));

    auto target = std::make_unique<OffscreenTarget>(CreationKey{}, width, height);
    functions.gen_framebuffers(1, &target->framebuffer);
    functions.gen_renderbuffers(1, &target->color_buffer);
    functions.bind_renderbuffer(gl_constants::renderbuffer, target->color_buffer);
    functions.renderbuffer_storage(gl_constants::renderbuffer, gl_constants::rgba8, width, height);
    functions.bind_framebuffer(gl_constants::framebuffer, target->framebuffer);
    functions.framebuffer_renderbuffer(gl_constants::framebuffer, gl_constants::color_attachment0,
                                       gl_constants::renderbuffer, target->color_buffer);
    if (functions.check_framebuffer_status(gl_constants::framebuffer) != gl_constants::framebuffer_complete)
        return Unexpected(std::format("cannot create a {}x{} framebuffer", width, height));
    glViewport(0, 0, width, height);
    return target;
}

OffscreenTarget::~OffscreenTarget()
{
    const FramebufferFunctions functions = LoadFramebufferFunctions();
    if (!functions.IsComplete())
        return;
    functions.bind_framebuffer(gl_constants::framebuffer, 0);
    functions.delete_framebuffers(1, &framebuffer);
    functions.delete_renderbuffers(1, &color_buffer);
}

void OffscreenTarget::Clear(float red, float green, float blue, float alpha) const
{
    glViewport(0, 0, width_pixels, height_pixels);
    glClearColor(red, green, blue, alpha);
    glClear(GL_COLOR_BUFFER_BIT);
}

std::vector<std::uint8_t> OffscreenTarget::ReadPixels() const
{
    const auto row_size = static_cast<std::size_t>(width_pixels) * bytes_per_pixel;
    std::vector<std::uint8_t> bottom_up_pixels(row_size * static_cast<std::size_t>(height_pixels));
    glFinish();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width_pixels, height_pixels, GL_RGBA, GL_UNSIGNED_BYTE, bottom_up_pixels.data());

    // OpenGL rows start at the bottom; image files start at the top.
    std::vector<std::uint8_t> top_down_pixels(bottom_up_pixels.size());
    const auto row_count = static_cast<std::size_t>(height_pixels);
    for (std::size_t row = 0; row < row_count; ++row)
    {
        const std::size_t source_row = row_count - 1 - row;
        std::copy_n(bottom_up_pixels.begin() + static_cast<std::ptrdiff_t>(source_row * row_size), row_size,
                    top_down_pixels.begin() + static_cast<std::ptrdiff_t>(row * row_size));
    }
    return top_down_pixels;
}

int OffscreenTarget::Width() const
{
    return width_pixels;
}

int OffscreenTarget::Height() const
{
    return height_pixels;
}

Expected<void, std::string> WritePng(std::span<const std::uint8_t> rgba_pixels, int width, int height,
                                     bool is_premultiplied, const std::filesystem::path& file_path)
{
    const std::vector<std::uint8_t> pixels = is_premultiplied
                                                 ? Unpremultiply(rgba_pixels)
                                                 : std::vector<std::uint8_t>(rgba_pixels.begin(), rgba_pixels.end());
    std::vector<std::uint8_t> png_bytes;
    const int row_stride_bytes = width * bytes_per_pixel;
    const int encoded = stbi_write_png_to_func(AppendToBuffer, &png_bytes, width, height, bytes_per_pixel,
                                               pixels.data(), row_stride_bytes);
    if (encoded == 0)
        return Unexpected(std::string("PNG encoding failed"));

    std::error_code error_code;
    if (file_path.has_parent_path())
        std::filesystem::create_directories(file_path.parent_path(), error_code);
    std::ofstream file_stream(file_path, std::ios::binary);
    file_stream.write(reinterpret_cast<const char*>(png_bytes.data()), static_cast<std::streamsize>(png_bytes.size()));
    if (!file_stream)
        return Unexpected(std::format("cannot write {}", PathToUtf8(file_path)));
    return {};
}
}
