#pragma once

#include "../Camera/BaseCamera.h"
#include "../Race/PursuitManager.h"
#include "FogParameters.h"
#include <GL/glew.h>
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>

namespace OpenNFS {
    // 真正的 OpenGL 3D 立体钉刺带、分界警示锥与安全缺口路面导引渲染器
    // 参与主场景与 60Hz 后视镜的完整 3D 深度测试（绝不穿透车身），与物理判定 100% 共用唯一世界坐标
    class PursuitHazardRenderer {
      public:
        ~PursuitHazardRenderer() {
            if (m_prog) glDeleteProgram(m_prog);
            if (m_vao) glDeleteVertexArrays(1, &m_vao);
            if (m_vbo) glDeleteBuffers(1, &m_vbo);
        }

        void Render(BaseCamera const &camera, PursuitHudState const &pursuit, float const totalTime, FogParameters const &fog) {
            if (!pursuit.active || pursuit.hazardKind == PursuitHazardKind::None) return;
            if (pursuit.hazardDist < -30.f || pursuit.hazardDist > 210.f) return;

            EnsureProgram();
            if (!m_prog || !m_vao || !m_vbo) return;

            m_verts.clear();
            m_verts.reserve(2400);

            glm::vec3 const &fwd = pursuit.hazardFwdDir;
            glm::vec3 const &right = pursuit.hazardRightDir;
            glm::vec3 const &up = pursuit.hazardUpDir;
            bool const flash = std::fmod(totalTime, 0.28f) < 0.14f;

            auto pushTri = [&](glm::vec3 const &a, glm::vec3 const &b, glm::vec3 const &c,
                               glm::vec3 const &n, glm::vec3 const &col) {
                m_verts.push_back({a, n, col});
                m_verts.push_back({b, n, col});
                m_verts.push_back({c, n, col});
            };
            auto pushQuad = [&](glm::vec3 const &a, glm::vec3 const &b, glm::vec3 const &c, glm::vec3 const &d,
                                glm::vec3 const &n, glm::vec3 const &col) {
                pushTri(a, b, c, n, col);
                pushTri(a, c, d, n, col);
            };
            // 沿路障局部坐标系 (right, up, fwd) 生成实体 3D 盒体
            auto pushBox = [&](glm::vec3 const &origin, glm::vec3 const &halfExt, glm::vec3 const &topCol, glm::vec3 const &sideCol) {
                glm::vec3 const rx = right * halfExt.x;
                glm::vec3 const uy = up * halfExt.y;
                glm::vec3 const fz = fwd * halfExt.z;
                glm::vec3 const p000 = origin - rx - uy - fz;
                glm::vec3 const p100 = origin + rx - uy - fz;
                glm::vec3 const p101 = origin + rx - uy + fz;
                glm::vec3 const p001 = origin - rx - uy + fz;
                glm::vec3 const p010 = origin - rx + uy - fz;
                glm::vec3 const p110 = origin + rx + uy - fz;
                glm::vec3 const p111 = origin + rx + uy + fz;
                glm::vec3 const p011 = origin - rx + uy + fz;
                pushQuad(p010, p110, p111, p011,  up, topCol);     // 顶面
                pushQuad(p000, p100, p110, p010, -fwd, sideCol);   // 迎车面
                pushQuad(p101, p001, p011, p111,  fwd, sideCol);   // 背面
                pushQuad(p001, p000, p010, p011, -right, sideCol); // 左侧
                pushQuad(p100, p101, p111, p110,  right, sideCol); // 右侧
            };
            // 生成四棱锥（用于金属尖刺与分界路锥）
            auto pushPyramid = [&](glm::vec3 const &baseCenter, float const halfX, float const halfZ,
                                   float const height, glm::vec3 const &col, bool const emissive = false) {
                glm::vec3 const b0 = baseCenter - right * halfX - fwd * halfZ;
                glm::vec3 const b1 = baseCenter + right * halfX - fwd * halfZ;
                glm::vec3 const b2 = baseCenter + right * halfX + fwd * halfZ;
                glm::vec3 const b3 = baseCenter - right * halfX + fwd * halfZ;
                glm::vec3 const tip = baseCenter + up * height;
                glm::vec3 const zeroN(0.f);
                pushTri(b0, b1, tip, emissive ? zeroN : glm::normalize(-fwd * 0.8f + up * 0.6f), col);
                pushTri(b1, b2, tip, emissive ? zeroN : glm::normalize( right * 0.8f + up * 0.6f), col * 0.90f);
                pushTri(b2, b3, tip, emissive ? zeroN : glm::normalize( fwd * 0.8f + up * 0.6f), col * 0.82f);
                pushTri(b3, b0, tip, emissive ? zeroN : glm::normalize(-right * 0.8f + up * 0.6f), col * 0.92f);
            };

            // 1. 车手模式：安全缺口 3D 贴地翠绿通导区 + 双前进导向人字箭头（带深度测试，稳贴路面绝不压车顶）
            if (!pursuit.beTheCop) {
                glm::vec3 const gStart = pursuit.gapStartWorld + up * 0.045f;
                glm::vec3 const gEnd = pursuit.gapEndWorld + up * 0.045f;
                glm::vec3 const gMid = (gStart + gEnd) * 0.5f;
                float const gSpan = glm::length(gEnd - gStart);
                glm::vec3 const greenBar(0.14f, 0.92f, 0.36f);
                glm::vec3 const greenBright(0.32f, 1.00f, 0.50f);

                // 前后两条清晰的绿色路面标线
                for (float zOff : {-0.46f, 0.46f}) {
                    glm::vec3 const a = gStart + fwd * (zOff - 0.07f);
                    glm::vec3 const b = gEnd   + fwd * (zOff - 0.07f);
                    glm::vec3 const c = gEnd   + fwd * (zOff + 0.07f);
                    glm::vec3 const d = gStart + fwd * (zOff + 0.07f);
                    pushQuad(a, b, c, d, glm::vec3(0.f), greenBar);
                }
                // 缺口中央两个醒目的前进方向绿色人字箭头（指向 fwd）
                float const arrowW = std::clamp(gSpan * 0.24f, 0.45f, 0.85f);
                for (float zOff : {-1.35f, -0.35f}) {
                    glm::vec3 const apex = gMid + fwd * (zOff + 0.45f) + up * 0.015f;
                    glm::vec3 const leftTip = gMid - right * arrowW + fwd * (zOff - 0.20f) + up * 0.015f;
                    glm::vec3 const rightTip = gMid + right * arrowW + fwd * (zOff - 0.20f) + up * 0.015f;
                    glm::vec3 const inner = gMid + fwd * (zOff + 0.12f) + up * 0.015f;
                    pushTri(leftTip, inner, apex, glm::vec3(0.f), greenBright);
                    pushTri(inner, rightTip, apex, glm::vec3(0.f), greenBright);
                }
            }

            // 2. 真正的 3D 立体钉刺带模型（金属基座长板 + 28 颗交错钢钉 + 战术发射箱 + 分界红白警示锥）
            if (pursuit.hazardKind == PursuitHazardKind::SpikeStrip) {
                glm::vec3 const sStart = pursuit.spikeStartWorld;
                glm::vec3 const sEnd = pursuit.spikeEndWorld;
                float const sLen = std::max(0.5f, glm::length(sEnd - sStart));

                // 2A. 12 节黑黄斜纹立体金属基座（底面深入 -0.09m 防坡道悬空，顶面抬至 +0.09m 高对比显眼）
                constexpr int kPlateSegs = 12;
                float const segHalfW = (sLen / kPlateSegs) * 0.51f;
                glm::vec3 const darkMetal(0.14f, 0.15f, 0.18f);
                glm::vec3 const warnYellow(0.98f, 0.78f, 0.10f);
                glm::vec3 const warnRed(0.96f, 0.20f, 0.14f);
                glm::vec3 const steelSide(0.26f, 0.28f, 0.33f);
                for (int i = 0; i < kPlateSegs; ++i) {
                    float const tm = (static_cast<float>(i) + 0.5f) / kPlateSegs;
                    glm::vec3 const segCenter = glm::mix(sStart, sEnd, tm);
                    glm::vec3 const topCol = (i & 1) ? warnYellow : darkMetal;
                    glm::vec3 const faceCol = (i & 1) ? warnYellow * 0.92f : steelSide;
                    pushBox(segCenter, {segHalfW, 0.09f, 0.36f}, topCol, faceCol);
                }

                // 2B. 前后双排共 28 颗立体 3D 金属尖刺锥（从底座 +0.09m 矗立至 +0.36m，车灯下熠熠反光）
                constexpr int kSpikesPerRow = 14;
                glm::vec3 const chromeBright(0.96f, 0.98f, 1.00f);
                glm::vec3 const spikeFlashCol = flash ? glm::vec3(1.00f, 0.90f, 0.25f) : glm::vec3(1.00f, 0.28f, 0.18f);
                for (int row = 0; row < 2; ++row) {
                    float const zOff = (row == 0) ? -0.17f : 0.17f;
                    for (int k = 0; k < kSpikesPerRow; ++k) {
                        float const frac = (static_cast<float>(k) + (row == 0 ? 0.35f : 0.65f)) / kSpikesPerRow;
                        glm::vec3 const base = glm::mix(sStart, sEnd, std::clamp(frac, 0.03f, 0.97f))
                                             + fwd * zOff + up * 0.085f;
                        // 偶数刺银铬金属质感，奇数刺亮黄/红高频警戒反光，中远距极易一眼认出是钉刺带！
                        bool const highlight = ((k + row) & 1) != 0;
                        pushPyramid(base, 0.068f, 0.068f, 0.27f, highlight ? spikeFlashCol : chromeBright, highlight);
                    }
                }

                // 2C. 外侧端 3D 警用橙黑战术展开发射箱
                glm::vec3 const outerEnd = pursuit.hazardGapLeft ? sEnd : sStart;
                pushBox(outerEnd + up * 0.14f, {0.28f, 0.22f, 0.44f}, glm::vec3(0.98f, 0.46f, 0.08f), glm::vec3(0.18f, 0.20f, 0.24f));

                // 2D. 紧贴安全缺口精准边界的 3D 红白反光路锥 + 顶部爆闪灯（标定 0 误差安全边界线）
                glm::vec3 const borderPt = pursuit.hazardGapLeft ? sStart : sEnd;
                pushBox(borderPt + up * 0.03f, {0.24f, 0.04f, 0.24f}, darkMetal, darkMetal);
                pushPyramid(borderPt + up * 0.06f, 0.21f, 0.21f, 0.86f, warnRed, false);
                // 路锥中段白色反光环带
                pushBox(borderPt + up * 0.48f, {0.115f, 0.085f, 0.115f}, glm::vec3(0.98f, 0.98f, 1.00f), glm::vec3(0.98f, 0.98f, 1.00f));
                // 路锥顶端高频红黄交替自发光爆闪警示灯
                glm::vec3 const beaconCol = flash ? glm::vec3(1.0f, 0.15f, 0.12f) : glm::vec3(1.0f, 0.88f, 0.16f);
                pushBox(borderPt + up * 0.96f, {0.10f, 0.10f, 0.10f}, beaconCol, beaconCol);
                pushPyramid(borderPt + up * 0.90f, 0.12f, 0.12f, 0.18f, beaconCol, true);
            }

            if (m_verts.empty()) return;

            glm::mat4 const vp = camera.projectionMatrix * camera.viewMatrix;
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);

            glUseProgram(m_prog);
            glUniformMatrix4fv(m_vpLoc, 1, GL_FALSE, glm::value_ptr(vp));
            glUniform3fv(m_fogColLoc, 1, glm::value_ptr(fog.colour));
            glUniform1f(m_fogEnabledLoc, fog.enabled ? 1.f : 0.f);
            glUniform3fv(m_camPosLoc, 1, glm::value_ptr(camera.position));

            glBindVertexArray(m_vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_verts.size() * sizeof(Vertex)), m_verts.data(), GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_verts.size()));
            glBindVertexArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glUseProgram(0);
            glEnable(GL_BLEND);
        }

      private:
        struct Vertex {
            glm::vec3 pos;
            glm::vec3 normal;
            glm::vec3 color;
        };

        void EnsureProgram() {
            if (m_prog != 0) return;
            char const *vsSrc = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
uniform mat4 uVP;
out vec3 vNormal;
out vec3 vColor;
out vec3 vWorldPos;
void main() {
    vNormal = aNormal;
    vColor = aColor;
    vWorldPos = aPos;
    gl_Position = uVP * vec4(aPos, 1.0);
}
)";
            char const *fsSrc = R"(#version 330 core
in vec3 vNormal;
in vec3 vColor;
in vec3 vWorldPos;
uniform vec3 uFogCol;
uniform float uFogEnabled;
uniform vec3 uCamPos;
out vec4 fragColor;
void main() {
    float nLen = length(vNormal);
    vec3 lit = vColor;
    if (nLen > 0.1) {
        vec3 n = vNormal / nLen;
        vec3 sunDir = normalize(vec3(0.38, 0.84, 0.38));
        float ndl = max(dot(n, sunDir), 0.0);
        float hemi = 0.52 + 0.48 * clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
        lit = vColor * (hemi * 0.62 + ndl * 0.65);
    }
    if (uFogEnabled > 0.5) {
        float dist = length(vWorldPos - uCamPos);
        float fogAmt = smoothstep(55.0, 210.0, dist) * 0.65;
        lit = mix(lit, uFogCol, fogAmt);
    }
    fragColor = vec4(clamp(lit, 0.0, 1.0), 1.0);
}
)";
            auto compile = [](GLenum type, char const *src) -> GLuint {
                GLuint s = glCreateShader(type);
                glShaderSource(s, 1, &src, nullptr);
                glCompileShader(s);
                return s;
            };
            GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
            GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
            m_prog = glCreateProgram();
            glAttachShader(m_prog, vs);
            glAttachShader(m_prog, fs);
            glLinkProgram(m_prog);
            glDeleteShader(vs);
            glDeleteShader(fs);

            m_vpLoc = glGetUniformLocation(m_prog, "uVP");
            m_fogColLoc = glGetUniformLocation(m_prog, "uFogCol");
            m_fogEnabledLoc = glGetUniformLocation(m_prog, "uFogEnabled");
            m_camPosLoc = glGetUniformLocation(m_prog, "uCamPos");

            glGenVertexArrays(1, &m_vao);
            glGenBuffers(1, &m_vbo);
            glBindVertexArray(m_vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, pos)));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, normal)));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, color)));
            glBindVertexArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }

        GLuint m_prog{};
        GLuint m_vao{};
        GLuint m_vbo{};
        GLint m_vpLoc{-1};
        GLint m_fogColLoc{-1};
        GLint m_fogEnabledLoc{-1};
        GLint m_camPosLoc{-1};
        std::vector<Vertex> m_verts;
    };
} // namespace OpenNFS
