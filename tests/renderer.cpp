#include <array>

#include <gtest/gtest.h>
#include <SDL3/SDL.h>
#include <glad/gl.h>

#include "tr/glapi/framebuffer.h"

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    const int result = RUN_ALL_TESTS();
    if (result == 0 && ::testing::UnitTest::GetInstance()->skipped_test_count())
        return 77;
    return result;
}

TEST(Renderer, RestoresNestedFramebufferStateAndReleasesAttachments)
{
    struct TestContext {
        SDL_Window* window{ nullptr };
        SDL_GLContext context{ nullptr };

        ~TestContext()
        {
            if (context)
                SDL_GL_DestroyContext(context);
            if (window)
                SDL_DestroyWindow(window);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    };

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        GTEST_SKIP() << SDL_GetError();
    TestContext testContext;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    testContext.window = SDL_CreateWindow("Framebuffer test", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!testContext.window)
        GTEST_SKIP() << SDL_GetError();
    testContext.context = SDL_GL_CreateContext(testContext.window);
    if (!testContext.context)
        GTEST_SKIP() << SDL_GetError();
    ASSERT_NE(gladLoadGL([](const char* name) { return reinterpret_cast<GLADapiproc>(SDL_GL_GetProcAddress(name)); }), 0);

    auto binding = [](GLenum parameter) {
        GLint value;
        glGetIntegerv(parameter, &value);
        return static_cast<GLuint>(value);
    };
    auto viewport = [] {
        std::array<GLint, 4> result;
        glGetIntegerv(GL_VIEWPORT, result.data());
        return result;
    };

    const std::array<GLint, 4> originalViewport{ 1, 2, 30, 31 };
    glViewport(1, 2, 30, 31);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    tr::gl::framebuffer_impl outer(16, 24);

    GLuint framebufferId, textureId, depthId;
    {
        outer.apply();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glEnable(GL_SCISSOR_TEST);
        glScissor(2, 3, 1, 1);
        tr::gl::framebuffer_impl inner(8, 8);
        inner.resize(12, 10);
        EXPECT_EQ(binding(GL_DRAW_FRAMEBUFFER_BINDING), outer.getFboId());
        EXPECT_EQ(binding(GL_READ_FRAMEBUFFER_BINDING), 0u);
        inner.enableDepthTest(false);
        inner.setClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        framebufferId = inner.getFboId();
        textureId = inner.getTexId();

        {
            inner.apply();
            EXPECT_EQ(binding(GL_DRAW_FRAMEBUFFER_BINDING), framebufferId);
            EXPECT_FALSE(glIsEnabled(GL_DEPTH_TEST));
            EXPECT_FALSE(glIsEnabled(GL_SCISSOR_TEST));
            glScissor(0, 0, 8, 8);
            EXPECT_EQ(viewport(), (std::array<GLint, 4>{ 0, 0, 12, 10 }));
            std::array<GLubyte, 4> pixel{ 0, 0, 0, 255 };
            glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
            EXPECT_EQ(pixel[3], 0);
            GLint attachment;
            glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &attachment);
            depthId = static_cast<GLuint>(attachment);
            inner.unapply();
        }

        EXPECT_EQ(binding(GL_DRAW_FRAMEBUFFER_BINDING), outer.getFboId());
        EXPECT_EQ(binding(GL_READ_FRAMEBUFFER_BINDING), 0u);
        EXPECT_EQ(viewport(), (std::array<GLint, 4>{ 0, 0, 16, 24 }));
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
        EXPECT_TRUE(glIsEnabled(GL_SCISSOR_TEST));
        std::array<GLint, 4> scissor;
        glGetIntegerv(GL_SCISSOR_BOX, scissor.data());
        EXPECT_EQ(scissor, (std::array<GLint, 4>{ 2, 3, 1, 1 }));
        EXPECT_EQ(binding(GL_DEPTH_WRITEMASK), 1u);
        outer.unapply();
    }

    EXPECT_EQ(binding(GL_DRAW_FRAMEBUFFER_BINDING), 0u);
    EXPECT_EQ(binding(GL_READ_FRAMEBUFFER_BINDING), 0u);
    EXPECT_EQ(viewport(), originalViewport);
    EXPECT_FALSE(glIsEnabled(GL_SCISSOR_TEST));
    EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    EXPECT_EQ(binding(GL_DEPTH_WRITEMASK), 0u);
    EXPECT_FALSE(glIsFramebuffer(framebufferId));
    EXPECT_FALSE(glIsTexture(textureId));
    EXPECT_FALSE(glIsRenderbuffer(depthId));
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}
