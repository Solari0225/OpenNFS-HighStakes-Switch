#include "WeatherRenderer.h"
#include "../Config.h"
#include <Shared/FSH/FshFile.h>
#include <stdexcept>

namespace OpenNFS {
    WeatherRenderer::WeatherRenderer() {
        m_shaders.SetVersion(ONFS_GL_VERSION);
        m_program = m_shaders.AddProgramFromExts({"../shaders/Weather.vert", "../shaders/Weather.frag"});
        m_shaders.UpdatePrograms();
        if (m_program && *m_program) {
            m_locDisplaySize = glGetUniformLocation(*m_program, "displaySize");
            m_locWeatherTexture = glGetUniformLocation(*m_program, "weatherTexture");
        }
    }
    WeatherRenderer::~WeatherRenderer() {
        glDeleteTextures(1, &m_particleTexture);
        glDeleteTextures(1, &m_dropTexture);
        glDeleteBuffers(1, &m_buffer);
        glDeleteVertexArrays(1, &m_vao);
    }
    void WeatherRenderer::Load(std::filesystem::path const &path, NFS3::Precipitation type) {
        LibOpenNFS::Shared::FshArchive archive;
        if (!archive.Load(path.string())) throw std::runtime_error("Cannot load weather archive: " + path.string());
        auto const suffix = type == NFS3::Precipitation::Snow ? "2" : "1";
        auto const *particle = archive.GetTexture(std::string("DRP") + suffix);
        auto const *drop = archive.GetTexture(std::string("SPL") + suffix);
        if (!particle || !drop) throw std::runtime_error("Weather archive is missing particle or splash textures");
        GLint previous;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        auto upload = [](auto const &source, GLuint &texture) {
            if (!texture) glGenTextures(1, &texture);
            auto const pixels = source.ToRGBA();
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, source.Width(), source.Height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        };
        upload(*particle, m_particleTexture);
        upload(*drop, m_dropTexture);
        glBindTexture(GL_TEXTURE_2D, previous);
        m_type = type;
    }
    void WeatherRenderer::Draw(std::vector<Vertex> const &vertices, GLuint texture) {
        if (vertices.empty()) return;
        glBindTexture(GL_TEXTURE_2D, texture);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
    }
    void WeatherRenderer::Render(NFS3::WeatherFrame const &frame, std::vector<NFS3::WeatherDropQuad> const &drops,
                                 float width, float height) {
        if (!m_particleTexture || !m_dropTexture || !m_program || !*m_program || width <= 0 || height <= 0) return;
        m_particlesBuf.clear();
        m_splashesBuf.clear();
        auto append = [](std::vector<Vertex> &output, auto const &vertices, unsigned count, float brightness) {
            constexpr unsigned triangles[]{0,1,2,0,2,3};
            constexpr float u[]{0,1,1,0}, v[]{1,1,0,0};
            for (unsigned i = 0; i < (count == 3 ? 3u : 6u); ++i) {
                unsigned const index = triangles[i];
                auto const &p = vertices[index];
                if (!std::isfinite(p.x) || !std::isfinite(p.y)) return;
            }
            for (unsigned i = 0; i < (count == 3 ? 3u : 6u); ++i) {
                unsigned const index = triangles[i];
                auto const &p = vertices[index];
                // Rain's triangle runs from trail tip to the two lower corners.
                float const textureU = count == 3 ? (index == 2 ? 1.f : 0.f) : u[index];
                float const textureV = count == 3 ? (index == 0 ? 1.f : 0.f) : v[index];
                output.push_back({p.x,p.y,textureU,textureV,brightness});
            }
        };
        m_particlesBuf.reserve(frame.particles.size() * 6);
        for (auto const &particle : frame.particles)
            append(m_particlesBuf, particle.vertices, particle.vertexCount, (m_type == NFS3::Precipitation::Snow ? 200.f : 126.f) / 255.f);
        for (auto const &drop : drops) append(m_splashesBuf, drop.vertices, 4, float(drop.colour & 255) / 255.f);
        if (m_particlesBuf.empty() && m_splashesBuf.empty()) return;

        if (!m_vao) {
            glGenVertexArrays(1, &m_vao);
            glGenBuffers(1, &m_buffer);
            glBindVertexArray(m_vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(2 * sizeof(float)));
        } else {
            glBindVertexArray(m_vao);
            glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
        }
        glActiveTexture(GL_TEXTURE0);
        glUseProgram(*m_program);
        if (m_locDisplaySize >= 0) glUniform2f(m_locDisplaySize, width, height);
        if (m_locWeatherTexture >= 0) glUniform1i(m_locWeatherTexture, 0);
        glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE, GL_ONE);
        Draw(m_particlesBuf, m_particleTexture);
        Draw(m_splashesBuf, m_dropTexture);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glBindVertexArray(0);
        glUseProgram(0);
    }
}
