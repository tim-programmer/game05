#pragma once

#include <vector>

#include <spdlog/spdlog.h>
#include <glad/gl.h>
#include <glm/glm.hpp>  

#include "tr_framebuffer.h"

#include "core_util.h"

namespace tr {
    namespace gl {
        struct framebuffer_impl final : public framebuffer::impl
        {
            explicit framebuffer_impl(size_t width, size_t height)
                : framebuffer::impl(width, height)
                , m_width(width)
                , m_height(height)
            {
                GLint previousDraw, previousRead, previousTexture;
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
                glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
                glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);

                glGenFramebuffers(1, &m_fbo);
                glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
                glGenTextures(1, &m_tex);
                glGenRenderbuffers(1, &m_rbo);
                resize(width, height);

                glBindTexture(GL_TEXTURE_2D, m_tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glBindTexture(GL_TEXTURE_2D, previousTexture);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_tex, 0);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_rbo);

                const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previousDraw);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, previousRead);
                if (status != GL_FRAMEBUFFER_COMPLETE) {
                    releaseAttachments();
                    log_throw("Framebuffer was not complete (0x{:x}).", status);
                }
            }

            ~framebuffer_impl() override { releaseAttachments(); }

            void apply() const override
            {
                auto& state = m_saved_states.emplace_back();
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &state.draw);
                glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &state.read);
                glGetIntegerv(GL_VIEWPORT, state.viewport);
                glGetIntegerv(GL_SCISSOR_BOX, state.scissorBox);
                state.scissorTest = glIsEnabled(GL_SCISSOR_TEST);
                glGetFloatv(GL_COLOR_CLEAR_VALUE, state.clearColor);
                glGetBooleanv(GL_DEPTH_WRITEMASK, &state.depthWrite);
                state.depthTest = glIsEnabled(GL_DEPTH_TEST);

                glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
                glViewport(0, 0, m_width, m_height);
                glDisable(GL_SCISSOR_TEST);
                glClearColor(m_clear_color.r, m_clear_color.g, m_clear_color.b, m_clear_color.a);
                if (m_clear_bits != GL_NONE) {
                    if (m_clear_bits & GL_DEPTH_BUFFER_BIT)
                        glDepthMask(GL_TRUE);
                    glClear(m_clear_bits);
                }

                setDepthState(m_depth_tested, m_depth_tested);
            }

            void unapply() const override
            {
                if (m_saved_states.empty())
                    return;
                const auto& state = m_saved_states.back();
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, state.draw);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, state.read);
                glViewport(state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
                glScissor(state.scissorBox[0], state.scissorBox[1], state.scissorBox[2], state.scissorBox[3]);
                if (state.scissorTest)
                    glEnable(GL_SCISSOR_TEST);
                else
                    glDisable(GL_SCISSOR_TEST);
                glClearColor(state.clearColor[0], state.clearColor[1], state.clearColor[2], state.clearColor[3]);
                setDepthState(state.depthTest, state.depthWrite);
                m_saved_states.pop_back();
            }

            void bindTexture() override
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m_tex);
            }

            void resize(size_t width, size_t height) override
            {
                if (width == 0 || height == 0)
                    return;
                m_width = width;
                m_height = height;
                GLint previousTexture, previousRenderbuffer;
                glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
                glGetIntegerv(GL_RENDERBUFFER_BINDING, &previousRenderbuffer);

                glBindTexture(GL_TEXTURE_2D, m_tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                    0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glBindTexture(GL_TEXTURE_2D, previousTexture);

                glBindRenderbuffer(GL_RENDERBUFFER, m_rbo);
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
                glBindRenderbuffer(GL_RENDERBUFFER, previousRenderbuffer);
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

        private:
            struct State {
                GLint draw;
                GLint read;
                GLint viewport[4];
                GLint scissorBox[4];
                GLfloat clearColor[4];
                GLboolean depthWrite;
                GLboolean depthTest;
                GLboolean scissorTest;
            };

            static void setDepthState(bool test, GLboolean write)
            {
                if (test)
                    glEnable(GL_DEPTH_TEST);
                else
                    glDisable(GL_DEPTH_TEST);
                glDepthMask(write);
            }

            void releaseAttachments()
            {
                glDeleteFramebuffers(1, &m_fbo);
                glDeleteRenderbuffers(1, &m_rbo);
                glDeleteTextures(1, &m_tex);
            }

            mutable std::vector<State> m_saved_states;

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