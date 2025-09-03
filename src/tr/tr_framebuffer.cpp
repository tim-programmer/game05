#include <spdlog/spdlog.h>
#include <glad/gl.h>
#include "tr_framebuffer.h"

namespace tr {

struct framebuffer_impl
{
    explicit framebuffer_impl(size_t width, size_t height) { (void) width; (void) height; };
    virtual ~framebuffer_impl() = default;
    virtual void apply() {}
    virtual void unapply() {}
    virtual void unbind() {}
    virtual void resize(size_t width, size_t height) { (void) width; (void) height; }
};


struct gl_framebuffer_impl final : public framebuffer_impl
{
    explicit gl_framebuffer_impl(size_t width, size_t height)
        : framebuffer_impl(width, height)
    {
        glGenFramebuffers(1, &fbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_);

        glGenTextures(1, &tex_);
        glBindTexture(GL_TEXTURE_2D, tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_, 0);

        glGenRenderbuffers(1, &rbo_);
        glBindRenderbuffer(GL_RENDERBUFFER, rbo_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo_);

        if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            spdlog::critical("Framebuffer was not complete.");
            std::exit(1);
        }
    }

    ~gl_framebuffer_impl() override = default;
    
    void apply() override 
    {
        if(fbo_ == 0) {
            spdlog::critical("Trying to bind an invalid framebuffer object.");
            std::exit(1);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    }
    
    void unapply() override 
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void unbind() override
    {
        // These unbind the current frame buffer, render buffer and texture.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
    }

    void resize(size_t width, size_t height) override
    {
        glBindTexture(GL_TEXTURE_2D, tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        glBindTexture(GL_TEXTURE_2D, 0);

        glBindRenderbuffer(GL_RENDERBUFFER, rbo_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
    }

    /// @brief  Frame buffer object.
    unsigned fbo_{ 0 };
    /// @brief  Render buffer object.
    unsigned rbo_{ 0 };
    /// @brief ID for the texture bound to the framebuffer.
    unsigned tex_{ 0 };
};

framebuffer framebuffer::create(std::string_view api, size_t width, size_t height)
{
    if(api == "opengl") {
        auto impl { std::unique_ptr<gl_framebuffer_impl>(new gl_framebuffer_impl(width, height)) };
        return framebuffer(std::move(impl), width, height);
    } else {
        spdlog::critical("Unrecognised graphics pipeline given {}.", api);
        std::exit(1);
    }
}

framebuffer::framebuffer(std::unique_ptr<framebuffer_impl> impl, size_t width, size_t height)
    : scoped_object{}
    , pimpl_{ std::move(impl) }
    , width_{ width }
    , height_{ height }
{
    unbind();
}

void framebuffer::unbind()
{
    pimpl_->unbind();
}

void framebuffer::apply()
{
    pimpl_->apply();
}

void framebuffer::unapply()
{
    pimpl_->unapply();
}

void framebuffer::resize(size_t width, size_t height)
{
    width_ = width;
    height_ = height;
    pimpl_->resize(width_, height_);
}

framebuffer::framebuffer(const framebuffer& rhs) noexcept
    : scoped_object{ rhs }
    , pimpl_{ new framebuffer_impl(*rhs.pimpl_) }
    , width_{ rhs.width_ }
    , height_{ rhs.height_ }
{
}

framebuffer& framebuffer::operator=(const framebuffer& rhs) noexcept
{
    if(this != &rhs) {
        width_ = rhs.width_;
        height_ = rhs.height_;
        pimpl_.reset(new framebuffer_impl(*rhs.pimpl_));
    }

    return *this;
}

framebuffer::~framebuffer()
{
}

}
