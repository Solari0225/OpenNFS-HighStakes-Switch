#pragma once
#include <GL/glew.h>
#include <stdexcept>
#include "../Config.h"

namespace OpenNFS {
    // A bounded offscreen colour/depth target. The scope restores the caller's
    // framebuffer and raster state even when a scene draw throws.
    class RearViewTarget {
      public:
        ~RearViewTarget() { glDeleteFramebuffers(1, &m_framebuffer); glDeleteTextures(1, &m_texture); glDeleteRenderbuffers(1, &m_depth); }
        RearViewTarget() = default;
        RearViewTarget(RearViewTarget const &) = delete;
        RearViewTarget &operator=(RearViewTarget const &) = delete;
        GLuint Texture() const { return m_texture; }
        template<class Draw> void Render(int width, int height, Draw draw) {
            struct Restore {
                ~Restore() {
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    int const mainW = static_cast<int>(Config::get().resX > 0 ? Config::get().resX : Config::get().windowSizeX);
                    int const mainH = static_cast<int>(Config::get().resY > 0 ? Config::get().resY : Config::get().windowSizeY);
                    if (mainW > 0 && mainH > 0) glViewport(0, 0, mainW, mainH);
                    glClearColor(0.f, 0.f, 0.f, 1.f);
                    glDepthMask(GL_TRUE);
                    glEnable(GL_DEPTH_TEST);
                    glDisable(GL_SCISSOR_TEST);
                }
            } restore;
            if (width <= 0 || height <= 0 || width > 1024 || height > 1024) throw std::invalid_argument("Invalid mirror size");
            if (!m_framebuffer) {
                glGenFramebuffers(1, &m_framebuffer); glGenTextures(1, &m_texture); glGenRenderbuffers(1, &m_depth);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
            if (m_width != width || m_height != height) {
                glBindTexture(GL_TEXTURE_2D, m_texture);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindRenderbuffer(GL_RENDERBUFFER, m_depth);
#ifdef __SWITCH__
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, width, height);
#else
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
#endif
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_texture, 0);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
                if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("Mirror framebuffer incomplete");
                m_width = width; m_height = height;
            }
            glViewport(0, 0, width, height); glDisable(GL_SCISSOR_TEST); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
            glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            draw();
        }
      private:
        GLuint m_framebuffer{}, m_texture{}, m_depth{};
        int m_width{}, m_height{};
    };
}
