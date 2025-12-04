#pragma once

#include <spdlog/spdlog.h>
#include <glad/gl.h>
#include <glm/glm.hpp>  

#include "glapi.h"
#include "tr_framebuffer.h"

#include "core_util.h"

namespace tr {
    namespace gl {
        struct framebuffer_impl final : public framebuffer::impl, public glapi
        {
            explicit framebuffer_impl(size_t width, size_t height)
                : framebuffer::impl(width, height)
                , m_width(width)
                , m_height(height)
            {
                glGenFramebuffers(1, &m_fbo);
                glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

                glGenTextures(1, &m_tex);
                glBindTexture(GL_TEXTURE_2D, m_tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_tex, 0);

                glGenRenderbuffers(1, &m_rbo);
                glBindRenderbuffer(GL_RENDERBUFFER, m_rbo);
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_rbo);

                // GLenum draw_buffer = GL_COLOR_ATTACHMENT0;
                // glDrawBuffers(1, &draw_buffer);

                if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                    log_throw("Framebuffer was not complete.");
                }
            }

            ~framebuffer_impl() override = default;
            
            void apply() const override 
            {
                if(m_fbo == 0) {
                    log_throw("Trying to bind an invalid framebuffer object.");
                }
                glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

                glViewport(0, 0, m_width, m_height);
                glClearColor(m_clear_color.r, m_clear_color.g, m_clear_color.b, m_clear_color.a);
                if(m_clear_bits != GL_NONE) {
                    glClear(m_clear_bits);
                }

                if(m_depth_tested) {
                    glEnable(GL_DEPTH_TEST);
                    m_depth_test_enabled = true;
                } else {
                    // XXX should we read the current depth test state and
                    // disable it here??
                    // Or track depth testing in a different module
                }
            }
            
            void unapply() const override 
            {
                if(m_depth_tested) {
                    glDisable(GL_DEPTH_TEST);
                    m_depth_test_enabled = false;
                }

                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            }

            void bindTexture() override
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m_tex);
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
                m_width = width;
                m_height = height;

                glBindTexture(GL_TEXTURE_2D, m_tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
                glBindTexture(GL_TEXTURE_2D, 0);

                glBindRenderbuffer(GL_RENDERBUFFER, m_rbo);
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
                glBindRenderbuffer(GL_RENDERBUFFER, 0);
            }

            void setClearColor(float r, float g, float b, float a) override
            {
                m_clear_color.r = r;
                m_clear_color.g = g;
                m_clear_color.b = b;
                m_clear_color.a = a;
            }

            void bufferClear(buffer_bits bits) override
            {
                m_clear_bits = GL_NONE;
                if(bits & buffer_bits::color) {
                    m_clear_bits |= GL_COLOR_BUFFER_BIT;
                }
                if(bits & buffer_bits::depth) {
                    m_clear_bits |= GL_DEPTH_BUFFER_BIT;
                }
                if(bits & buffer_bits::stencil) {
                    m_clear_bits |= GL_STENCIL_BUFFER_BIT;
                }
            }

            void enableDepthTest(bool en) override
            {
                m_depth_tested = en;
            }

            unsigned getFboId() const noexcept override { return m_fbo; }
            int getTexId() const noexcept override { return m_tex; }

            /// @brief  Frame buffer object.
            unsigned m_fbo{ 0 };
            /// @brief  Render buffer object.
            unsigned m_rbo{ 0 };
            /// @brief ID for the texture bound to the framebuffer.
            unsigned m_tex{ 0 };

            glm::vec4 m_clear_color{ 0.0f, 0.0f, 0.0f, 1.0f };
            GLenum m_clear_bits{ GL_COLOR_BUFFER_BIT };
            bool m_depth_tested{ true };
            size_t m_width;
            size_t m_height;
        };
    } // namespace gl
} // namespace tr