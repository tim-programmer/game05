#pragma once

#include <string_view>
#include "tr_scope.h"

namespace tr {

struct framebuffer_impl;

// Represents a single instance of a frame buffer.
class framebuffer : public scoped_object
{
public:
    ~framebuffer() override;
    void resize(size_t width, size_t height);
    void apply() override;
    void unapply() override;
    size_t width() const { return width_; }
    float widthf() const { return static_cast<float>(width_); }
    size_t height() const { return height_; }
    float heightf() const { return static_cast<float>(height_); }

    // moveable
    framebuffer(framebuffer&&) noexcept = default;
    framebuffer& operator=(framebuffer&&) noexcept = default;

    // copyable
    framebuffer(const framebuffer&) noexcept;
    framebuffer& operator=(const framebuffer&) noexcept;

    friend class pipeline_factory;
private:
    static framebuffer create(std::string_view api, size_t width, size_t height);
    explicit framebuffer(std::unique_ptr<framebuffer_impl> impl, size_t width, size_t height);
    /// @brief Helper function to unbind the currently bound buffers.
    void unbind();
    std::unique_ptr<framebuffer_impl> pimpl_{ };
    /// @brief Width of the frame buffer.
    size_t width_{ 0 };
    /// @brief Height of the frame buffer.
    size_t height_{ 0 };
};

}
