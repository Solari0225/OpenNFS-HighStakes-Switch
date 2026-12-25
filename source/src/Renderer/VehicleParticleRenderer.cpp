#include "VehicleParticleRenderer.h"
#include "../Config.h"
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <numbers>

namespace OpenNFS {
    VehicleParticleRenderer::VehicleParticleRenderer() {
        m_shaders.SetVersion(ONFS_GL_VERSION);
        m_shaders.SetPreambleFile(SHADER_PREAMBLE_PATH);
        m_program = m_shaders.AddProgramFromExts({"../shaders/VehicleParticle.vert", "../shaders/VehicleParticle.frag"});
        m_shaders.UpdatePrograms();
        if (m_program && *m_program) {
            GLuint const p = *m_program;
            m_locViewProj = glGetUniformLocation(p, "viewProjection");
            m_locView = glGetUniformLocation(p, "view");
            m_locSprites = glGetUniformLocation(p, "sprites");
            m_locFogEnabled = glGetUniformLocation(p, "fogEnabled");
            m_locFogDistScale = glGetUniformLocation(p, "fogDistanceScale");
            m_locGlide3dfx = glGetUniformLocation(p, "glide3dfx");
            m_locGlideDither = glGetUniformLocation(p, "glideDither");
            m_locFogColour = glGetUniformLocation(p, "fogColour");
            m_locFogTable = glGetUniformLocation(p, "fogTable");
        }
    }
    VehicleParticleRenderer::~VehicleParticleRenderer() {
        glDeleteTextures(1, &m_texture); glDeleteBuffers(1, &m_buffer); glDeleteVertexArrays(1, &m_vao);
    }
    void VehicleParticleRenderer::Load(LibOpenNFS::ParticleAssets const &assets) {
        constexpr unsigned Size = 32; // Original tyre sprites; smaller spark images are expanded.
        glGenTextures(1, &m_texture); glBindTexture(GL_TEXTURE_2D_ARRAY, m_texture);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, Size, Size, assets.images.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        std::vector<std::uint8_t> pixels(Size * Size * 4);
        for (unsigned layer = 0; layer < assets.images.size(); ++layer) {
            auto const &image = assets.images[layer];
            std::fill(pixels.begin(), pixels.end(), 0);
            if (image.width && image.height)
                for (unsigned y = 0; y < Size; ++y)
                    for (unsigned x = 0; x < Size; ++x) {
                        auto const source = ((y * image.height / Size) * image.width + x * image.width / Size) * 4;
                        std::copy_n(image.rgba.data() + source, 4, pixels.data() + (y * Size + x) * 4);
                    }
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, layer, Size, Size, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        }
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    void VehicleParticleRenderer::Render(BaseCamera const &camera, VehicleParticles const &system, FogParameters const &fog) {
        if (!system.ActiveCount() || !m_program || !*m_program) return;
        auto const &view = camera.viewMatrix;
        m_sortedBuf.clear();
        for (auto const &particle : system.Particles()) {
            if (!particle.remaining || particle.size <= 0.005f || particle.colour.a <= 0.005f) continue;
            glm::vec4 const vp = view * glm::vec4(particle.position, 1.0f);
            float const depth = -vp.z;
#ifdef __SWITCH__
            // 剔除相机背后、贴脸糊镜（单颗占满全屏）以及 58m 外远景细小粒子，保护像素填充率
            if (depth <= 1.75f || depth > 58.0f) continue;
            if (std::abs(vp.x) > depth * 1.25f + particle.size || std::abs(vp.y) > depth * 0.90f + particle.size) continue;
            float const ratio = particle.size / depth;
            float const fill = ratio * ratio * 1.55f;
#else
            if (depth <= 0.5f || depth > 140.0f) continue;
            float const fill = 0.f;
#endif
            m_sortedBuf.push_back({&particle, depth, fill});
        }
        if (m_sortedBuf.empty()) return;

#ifdef __SWITCH__
        // 屏幕像素混合面积硬预算（按近→远优先保留视觉主烟雾，满额即裁冗余重叠片，再翻转回远→近正确混合）
        std::sort(m_sortedBuf.begin(), m_sortedBuf.end(),
                  [](SortedParticle const &a, SortedParticle const &b) { return a.depth < b.depth; });
        constexpr float kMaxScreenFillBudget = 1.65f;
        constexpr size_t kMaxSwitchParticles = 68;
        float accumFill = 0.f;
        size_t keepCount = 0;
        for (size_t i = 0; i < m_sortedBuf.size() && keepCount < kMaxSwitchParticles; ++i) {
            if (keepCount >= 10 && accumFill + m_sortedBuf[i].screenFill > kMaxScreenFillBudget) {
                continue;
            }
            accumFill += m_sortedBuf[i].screenFill;
            m_sortedBuf[keepCount++] = m_sortedBuf[i];
        }
        m_sortedBuf.resize(keepCount);
        std::reverse(m_sortedBuf.begin(), m_sortedBuf.end());
#else
        std::stable_sort(m_sortedBuf.begin(), m_sortedBuf.end(),
                         [](SortedParticle const &a, SortedParticle const &b) { return a.depth > b.depth; });
#endif

        glm::vec3 const right{view[0][0], view[1][0], view[2][0]}, up{view[0][1], view[1][1], view[2][1]};
        m_verticesBuf.clear();
        m_verticesBuf.reserve(m_sortedBuf.size() * 6);
        for (auto const &item : m_sortedBuf) {
            auto const *p = item.p;
            float const angle = p->turns * 2.f * std::numbers::pi_v<float>;
            float const c = std::cos(angle), s = std::sin(angle);
            // 极近镜头平滑缩减尺寸，避免单颗大烟雾突然横扫半屏
            float const nearScale = std::clamp((item.depth - 1.5f) * 0.5f, 0.35f, 1.0f);
            float const drawSize = p->size * nearScale;
            auto const x = (right * c + up * s) * drawSize;
            auto const y = (up * c - right * s) * drawSize;
            glm::vec3 const corners[]{p->position - x + y, p->position - x - y, p->position + x - y, p->position + x + y};
            glm::vec2 const uv[]{{0,0},{0,1},{1,1},{1,0}};
            float const addFlag = system.Assets().definitions[p->type].additive ? 1.f : 0.f;
            for (unsigned i : {0u,1u,2u,0u,2u,3u})
                m_verticesBuf.push_back({corners[i], {uv[i], float(p->type)}, p->colour, addFlag});
        }
        if (m_verticesBuf.empty()) return;
        if (!m_texture) Load(system.Assets());
        if (!m_vao) {
            glGenVertexArrays(1, &m_vao);
            glGenBuffers(1, &m_buffer);
            glBindVertexArray(m_vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
            for (unsigned attribute = 0; attribute < 4; ++attribute) glEnableVertexAttribArray(attribute);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, position)));
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, uv)));
            glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, colour)));
            glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, additive)));
        } else {
            glBindVertexArray(m_vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
        }
        size_t const uploadBytes = m_verticesBuf.size() * sizeof(Vertex);
        if (uploadBytes > m_bufferCapacity) {
            m_bufferCapacity = std::max(uploadBytes, size_t(VehicleParticles::Capacity) * 6 * sizeof(Vertex));
            glBufferData(GL_ARRAY_BUFFER, m_bufferCapacity, nullptr, GL_STREAM_DRAW);
        } else {
            glBufferData(GL_ARRAY_BUFFER, m_bufferCapacity, nullptr, GL_STREAM_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, uploadBytes, m_verticesBuf.data());
        glActiveTexture(GL_TEXTURE0);
        glUseProgram(*m_program);
        glBindTexture(GL_TEXTURE_2D_ARRAY, m_texture);
        auto const matrix = camera.projectionMatrix * view;
        if (m_locViewProj >= 0) glUniformMatrix4fv(m_locViewProj, 1, GL_FALSE, glm::value_ptr(matrix));
        if (m_locView >= 0) glUniformMatrix4fv(m_locView, 1, GL_FALSE, glm::value_ptr(view));
        if (m_locSprites >= 0) glUniform1i(m_locSprites, 0);
        if (m_locFogEnabled >= 0) glUniform1i(m_locFogEnabled, fog.enabled ? 1 : 0);
        if (m_locFogDistScale >= 0) glUniform1f(m_locFogDistScale, fog.distanceScale);
        if (m_locGlide3dfx >= 0) glUniform1i(m_locGlide3dfx, fog.glide3dfx ? 1 : 0);
        if (m_locGlideDither >= 0) glUniform1i(m_locGlideDither, fog.glideDither ? 1 : 0);
        if (m_locFogColour >= 0) glUniform3fv(m_locFogColour, 1, glm::value_ptr(fog.colour));
        if (m_locFogTable >= 0) glUniform1fv(m_locFogTable, static_cast<GLsizei>(fog.table.size()), fog.table.data());
        glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_verticesBuf.size()));
        glDepthMask(GL_TRUE);
        glBindVertexArray(0);
        glUseProgram(0);
    }
}
