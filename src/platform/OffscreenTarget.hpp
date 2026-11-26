#pragma once

#include "core/Expected.hpp"
#include "platform/GlfwSession.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct GLFWwindow;

namespace gbva::platform
{
// Makes sure the calling thread has an OpenGL 3.3 context: the GUI's when it exists,
// otherwise one from a hidden GLFW window, for command line PNG rendering.
class OffscreenContext
{
    struct CreationKey
    {
        explicit CreationKey() = default;
    };

public:
    static Expected<std::unique_ptr<OffscreenContext>, std::string> Acquire();

    explicit OffscreenContext(CreationKey creation_key);
    ~OffscreenContext();

    OffscreenContext(const OffscreenContext&) = delete;
    OffscreenContext& operator=(const OffscreenContext&) = delete;
    OffscreenContext(OffscreenContext&&) = delete;
    OffscreenContext& operator=(OffscreenContext&&) = delete;

private:
    struct GlfwWindowDeleter
    {
        void operator()(GLFWwindow* glfw_window) const;
    };

    GlfwSession glfw_session;
    std::unique_ptr<GLFWwindow, GlfwWindowDeleter> hidden_window;
};

// An RGBA8 framebuffer object of width x height pixels, bound while it exists.
class OffscreenTarget
{
    struct CreationKey
    {
        explicit CreationKey() = default;
    };

public:
    static Expected<std::unique_ptr<OffscreenTarget>, std::string> Create(int width, int height);

    OffscreenTarget(CreationKey creation_key, int width, int height);
    ~OffscreenTarget();

    OffscreenTarget(const OffscreenTarget&) = delete;
    OffscreenTarget& operator=(const OffscreenTarget&) = delete;
    OffscreenTarget(OffscreenTarget&&) = delete;
    OffscreenTarget& operator=(OffscreenTarget&&) = delete;

    void Clear(float red, float green, float blue, float alpha) const;

    // Rows from top to bottom, 4 bytes per pixel.
    std::vector<std::uint8_t> ReadPixels() const;
    int Width() const;
    int Height() const;

private:
    unsigned int framebuffer = 0;
    unsigned int color_buffer = 0;
    int width_pixels = 0;
    int height_pixels = 0;
};

// Encodes RGBA pixels (rows from the top) as a PNG file. With is_premultiplied, colours of partly
// transparent pixels are divided by their alpha first, as OpenGL blending premultiplies them.
Expected<void, std::string> WritePng(std::span<const std::uint8_t> rgba_pixels, int width, int height,
                                     bool is_premultiplied, const std::filesystem::path& file_path);
}
