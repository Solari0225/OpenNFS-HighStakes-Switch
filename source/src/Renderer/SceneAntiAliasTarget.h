#pragma once

#include <GL/glew.h>
#include <algorithm>
#include <cmath>
#include "../Util/Logger.h"

namespace OpenNFS {
    // 赛内 3D 场景专用三档实时抗锯齿管线（仅作用于 3D 世界，不模糊后续 HUD / 小地图 / 文字 / 菜单）
    // 0 = Off（零离屏开销直绘默认帧缓冲）
    // 1 = FXAA（1.0× 高质量 NVIDIA FXAA 3.11 风格边缘抗锯齿，低开销、兼顾几何与树叶镂空边）
    // 2 = SSAA（超分辨率渲染 + 4-tap RGSS 旋转网格高质量下采样：掌机 720p -> 1706x960 (1.33x)，
    //           底座 1080p -> 2304x1296 (1.20x)，全像素几何+镂空+高光级抗锯齿，且 100% 规避
    //           switch-mesa 20.1 离屏 MSAA FBO 驱动半屏/黑屏缺陷）
    class SceneAntiAliasTarget {
      public:
        static constexpr int kModeOff = 0;
        static constexpr int kModeFxaa = 1;
        static constexpr int kModeSsaa = 2;

        SceneAntiAliasTarget() = default;
        SceneAntiAliasTarget(SceneAntiAliasTarget const &) = delete;
        SceneAntiAliasTarget &operator=(SceneAntiAliasTarget const &) = delete;

        ~SceneAntiAliasTarget() {
            ReleaseAll();
        }

        int ActiveMode() const { return m_activeMode; }

        bool BeginScene(int const requestedMode, int const screenW, int const screenH) {
            m_activeMode = kModeOff;
            int const mode = std::clamp(requestedMode, kModeOff, kModeSsaa);
            if (mode == kModeOff || screenW <= 0 || screenH <= 0) {
                ReleaseBuffers();
                return false;
            }

            int targetW = screenW;
            int targetH = screenH;
            if (mode == kModeSsaa) {
                // 掌机 720p 采用 1.333x (1706x960, 1.78x 像素)，底座 1080p 采用 1.20x (2304x1296, 1.44x 像素)
                // 在 Tegra X1 带宽预算内提供媲美甚至超越 2x MSAA 的全场景锐利超采样抗锯齿
                float const scale = (screenH <= 760) ? (4.0f / 3.0f) : 1.20f;
                targetW = std::min(2560, static_cast<int>(std::lround(screenW * scale)) & ~1);
                targetH = std::min(1440, static_cast<int>(std::lround(screenH * scale)) & ~1);
            }

            if (mode == kModeFxaa && !EnsureFxaaShader()) return false;
            if (mode == kModeSsaa && !EnsureSsaaShader()) return false;
            if (!EnsureFbo(targetW, targetH, mode == kModeSsaa ? "SSAA" : "FXAA")) {
                return false;
            }

            glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
            glViewport(0, 0, m_width, m_height);
            glDisable(GL_SCISSOR_TEST);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glClearColor(0.f, 0.f, 0.f, 1.f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            m_activeMode = mode;
            return true;
        }

        void EndSceneAndResolve(int const screenW, int const screenH) {
            if (m_activeMode == kModeOff) return;

            GLuint const prog = (m_activeMode == kModeSsaa) ? m_ssaaProgram : m_fxaaProgram;
            GLint const uTex = (m_activeMode == kModeSsaa) ? m_uSsaaTex : m_uFxaaTex;
            GLint const uInv = (m_activeMode == kModeSsaa) ? m_uSsaaInvRes : m_uFxaaInvRes;

            if (prog && m_colorTex) {
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, screenW, screenH);
                glDisable(GL_SCISSOR_TEST);
                glDisable(GL_DEPTH_TEST);
                glDepthMask(GL_FALSE);
                glDisable(GL_BLEND);
                glDisable(GL_CULL_FACE);

                glUseProgram(prog);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m_colorTex);
                glUniform1i(uTex, 0);
                glUniform2f(uInv, 1.0f / static_cast<float>(std::max(1, m_width)),
                            1.0f / static_cast<float>(std::max(1, m_height)));

                glBindVertexArray(m_emptyVao);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glBindVertexArray(0);
                glBindTexture(GL_TEXTURE_2D, 0);
                glUseProgram(0);
            }

            // 还原标准默认帧缓冲状态，保障后续 HUD / 小地图 / 暂停菜单 / ImGui 零状态污染
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, screenW, screenH);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glActiveTexture(GL_TEXTURE0);
            m_activeMode = kModeOff;
        }

      private:
        static GLuint CompileProgram(char const *vsSrc, char const *fsSrc, char const *tag) {
            auto compile = [&](GLenum type, char const *src) -> GLuint {
                GLuint sh = glCreateShader(type);
                glShaderSource(sh, 1, &src, nullptr);
                glCompileShader(sh);
                GLint ok = 0;
                glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
                if (!ok) {
                    char log[512]{};
                    glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
                    LOG(WARNING) << "[AA] " << tag << " shader compile failed: " << log;
                    glDeleteShader(sh);
                    return 0;
                }
                return sh;
            };
            GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
            GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
            if (!vs || !fs) {
                if (vs) glDeleteShader(vs);
                if (fs) glDeleteShader(fs);
                return 0;
            }
            GLuint prog = glCreateProgram();
            glAttachShader(prog, vs);
            glAttachShader(prog, fs);
            glLinkProgram(prog);
            glDeleteShader(vs);
            glDeleteShader(fs);
            GLint linked = 0;
            glGetProgramiv(prog, GL_LINK_STATUS, &linked);
            if (!linked) {
                char log[512]{};
                glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
                LOG(WARNING) << "[AA] " << tag << " program link failed: " << log;
                glDeleteProgram(prog);
                return 0;
            }
            return prog;
        }

        static char const *FullscreenVertSrc() {
            return R"GLSL(#version 330 core
out vec2 vUv;
void main() {
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)GLSL";
        }

        bool EnsureFxaaShader() {
            if (m_fxaaProgram) return true;
            if (m_fxaaFailed) return false;

            static char const *kFxaaFragSrc = R"GLSL(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uSceneTex;
uniform vec2 uInvRes;

float Luma(vec3 rgb) {
    return dot(rgb, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec3 rgbM  = texture(uSceneTex, vUv).rgb;
    vec3 rgbNW = texture(uSceneTex, vUv + vec2(-1.0, -1.0) * uInvRes).rgb;
    vec3 rgbNE = texture(uSceneTex, vUv + vec2( 1.0, -1.0) * uInvRes).rgb;
    vec3 rgbSW = texture(uSceneTex, vUv + vec2(-1.0,  1.0) * uInvRes).rgb;
    vec3 rgbSE = texture(uSceneTex, vUv + vec2( 1.0,  1.0) * uInvRes).rgb;

    float lumaM  = Luma(rgbM);
    float lumaNW = Luma(rgbNW);
    float lumaNE = Luma(rgbNE);
    float lumaSW = Luma(rgbSW);
    float lumaSE = Luma(rgbSE);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    float lumaRange = lumaMax - lumaMin;

    if (lumaRange < max(0.042, lumaMax * 0.125)) {
        fragColor = vec4(rgbM, 1.0);
        return;
    }

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * 0.125), 1.0 / 128.0);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, vec2(-6.0), vec2(6.0)) * uInvRes;

    vec3 rgbA = 0.5 * (
        texture(uSceneTex, vUv + dir * (1.0 / 3.0 - 0.5)).rgb +
        texture(uSceneTex, vUv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 rgbB = rgbA * 0.5 + 0.25 * (
        texture(uSceneTex, vUv + dir * -0.5).rgb +
        texture(uSceneTex, vUv + dir *  0.5).rgb);

    float lumaB = Luma(rgbB);
    vec3 finalRgb = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
    fragColor = vec4(mix(rgbM, finalRgb, 0.78), 1.0);
}
)GLSL";

            m_fxaaProgram = CompileProgram(FullscreenVertSrc(), kFxaaFragSrc, "FXAA");
            if (!m_fxaaProgram) {
                m_fxaaFailed = true;
                return false;
            }
            m_uFxaaTex = glGetUniformLocation(m_fxaaProgram, "uSceneTex");
            m_uFxaaInvRes = glGetUniformLocation(m_fxaaProgram, "uInvRes");
            if (!m_emptyVao) glGenVertexArrays(1, &m_emptyVao);
            LOG(INFO) << "[AA] FXAA 3.11 post-process shader ready";
            return true;
        }

        bool EnsureSsaaShader() {
            if (m_ssaaProgram) return true;
            if (m_ssaaFailed) return false;

            // 4-tap Rotated-Grid (RGSS) 超采样下采样滤波器 + 轻微微锐化对比还原，
            // 兼顾斜线、树叶透明镂空、电线杆与车漆细高光的无锯齿清晰表现
            static char const *kSsaaFragSrc = R"GLSL(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uSceneTex;
uniform vec2 uInvRes;

void main() {
    vec3 c0 = texture(uSceneTex, vUv + vec2(-0.375, -0.125) * uInvRes).rgb;
    vec3 c1 = texture(uSceneTex, vUv + vec2( 0.125, -0.375) * uInvRes).rgb;
    vec3 c2 = texture(uSceneTex, vUv + vec2( 0.375,  0.125) * uInvRes).rgb;
    vec3 c3 = texture(uSceneTex, vUv + vec2(-0.125,  0.375) * uInvRes).rgb;
    vec3 avg = 0.25 * (c0 + c1 + c2 + c3);
    vec3 center = texture(uSceneTex, vUv).rgb;
    // 温和对比增强（0.14），抵消下采样微柔化，画面更通透锐利
    vec3 sharp = clamp(avg + (center - avg) * 0.14, 0.0, 1.0);
    fragColor = vec4(sharp, 1.0);
}
)GLSL";

            m_ssaaProgram = CompileProgram(FullscreenVertSrc(), kSsaaFragSrc, "SSAA");
            if (!m_ssaaProgram) {
                m_ssaaFailed = true;
                return false;
            }
            m_uSsaaTex = glGetUniformLocation(m_ssaaProgram, "uSceneTex");
            m_uSsaaInvRes = glGetUniformLocation(m_ssaaProgram, "uInvRes");
            if (!m_emptyVao) glGenVertexArrays(1, &m_emptyVao);
            LOG(INFO) << "[AA] SSAA RGSS downsample shader ready";
            return true;
        }

        bool EnsureFbo(int const width, int const height, char const *modeTag) {
            if (m_fbo && m_width == width && m_height == height) return true;
            ReleaseBuffers();

            glGenFramebuffers(1, &m_fbo);
            glGenTextures(1, &m_colorTex);
            glGenRenderbuffers(1, &m_depthRbo);

            glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
            glBindTexture(GL_TEXTURE_2D, m_colorTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTex, 0);

            glBindRenderbuffer(GL_RENDERBUFFER, m_depthRbo);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthRbo);

            GLenum const status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            if (status != GL_FRAMEBUFFER_COMPLETE) {
                LOG(WARNING) << "[AA] " << modeTag << " framebuffer incomplete: 0x" << std::hex << status << std::dec;
                ReleaseBuffers();
                return false;
            }
            m_width = width;
            m_height = height;
            LOG(INFO) << "[AA] " << modeTag << " target ready (" << width << "x" << height << ")";
            return true;
        }

        void ReleaseBuffers() {
            if (m_fbo) { glDeleteFramebuffers(1, &m_fbo); m_fbo = 0; }
            if (m_colorTex) { glDeleteTextures(1, &m_colorTex); m_colorTex = 0; }
            if (m_depthRbo) { glDeleteRenderbuffers(1, &m_depthRbo); m_depthRbo = 0; }
            m_width = 0;
            m_height = 0;
        }

        void ReleaseAll() {
            ReleaseBuffers();
            if (m_fxaaProgram) { glDeleteProgram(m_fxaaProgram); m_fxaaProgram = 0; }
            if (m_ssaaProgram) { glDeleteProgram(m_ssaaProgram); m_ssaaProgram = 0; }
            if (m_emptyVao) { glDeleteVertexArrays(1, &m_emptyVao); m_emptyVao = 0; }
        }

        GLuint m_fbo{};
        GLuint m_colorTex{};
        GLuint m_depthRbo{};
        GLuint m_fxaaProgram{};
        GLuint m_ssaaProgram{};
        GLuint m_emptyVao{};
        GLint m_uFxaaTex{-1};
        GLint m_uFxaaInvRes{-1};
        GLint m_uSsaaTex{-1};
        GLint m_uSsaaInvRes{-1};

        int m_width{};
        int m_height{};
        int m_activeMode{kModeOff};
        bool m_fxaaFailed{false};
        bool m_ssaaFailed{false};
    };
} // namespace OpenNFS
