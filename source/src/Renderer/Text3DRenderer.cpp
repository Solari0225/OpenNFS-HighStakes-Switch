#include "Text3DRenderer.h"
#include "../UI/Utf8.h"
#include <algorithm>
#include <vector>

namespace OpenNFS {
    Text3DRenderer::Text3DRenderer() {
        InitQuadBuffers();
        FT_Library ft;
        CHECK_F(!FT_Init_FreeType(&ft), "Failed to initialize FreeType library");
        if (!m_fontAtlas.Initialise(ft, "../resources/ui/fonts/zh_cn.ttf", 24)) {
            m_fontAtlas.Initialise(ft, "../resources/ui/fonts/Roboto-VariableFont_wdth,wght.ttf", 24);
        }
        FT_Done_FreeType(ft);
    }

    Text3DRenderer::~Text3DRenderer() {
        if (m_charQuadVAO != 0) {
            glDeleteVertexArrays(1, &m_charQuadVAO);
        }
        if (m_charQuadVBO != 0) {
            glDeleteBuffers(1, &m_charQuadVBO);
        }
        m_textBillboardShader.cleanup();
    }

    void Text3DRenderer::InitQuadBuffers() {
        glGenVertexArrays(1, &m_charQuadVAO);
        glGenBuffers(1, &m_charQuadVBO);
        glBindVertexArray(m_charQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_charQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * 6 * 4 * 64, nullptr, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    void Text3DRenderer::RenderText3D(std::string const &text, glm::vec3 const &worldPos, BaseCamera const &camera, float const scale,
                                      glm::vec4 const &colour) const {
        if (text.empty()) return;
        m_fontAtlas.EnsureGlyphs(text);

        float totalWidth = 0.f;
        {
            std::string_view rem = text;
            while (!rem.empty()) {
                uint32_t const cp = NextUtf8CodePoint(rem);
                totalWidth += m_fontAtlas.GetCharacter(cp).ax;
            }
        }

        float const invW = 1.0f / static_cast<float>(std::max(1u, m_fontAtlas.GetWidth()));
        float const invH = 1.0f / static_cast<float>(std::max(1u, m_fontAtlas.GetHeight()));
        float xOffset = -totalWidth * 0.5f;

        std::vector<GLfloat> vertices;
        vertices.reserve(text.size() * 24);
        {
            std::string_view rem = text;
            while (!rem.empty()) {
                uint32_t const cp = NextUtf8CodePoint(rem);
                auto const &ch = m_fontAtlas.GetCharacter(cp);
                if (ch.bw == 0 || ch.bh == 0) {
                    xOffset += ch.ax;
                    continue;
                }
                float const w = ch.bw;
                float const h = ch.bh;
                float const xpos = xOffset + ch.bl;
                float const ypos = -(ch.bh - ch.bt);
                float const tx = ch.tx;
                float const ty = ch.ty;
                float const tx2 = tx + ch.bw * invW;
                float const ty2 = ty + ch.bh * invH;
                vertices.insert(vertices.end(), {
                    xpos,     ypos + h, tx,  ty,
                    xpos,     ypos,     tx,  ty2,
                    xpos + w, ypos,     tx2, ty2,
                    xpos,     ypos + h, tx,  ty,
                    xpos + w, ypos,     tx2, ty2,
                    xpos + w, ypos + h, tx2, ty,
                });
                xOffset += ch.ax;
            }
        }
        if (vertices.empty()) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        m_textBillboardShader.use();
        m_textBillboardShader.loadMatrices(camera.projectionMatrix, camera.viewMatrix);
        m_textBillboardShader.loadColour(colour);
        m_textBillboardShader.loadBillboardPos(worldPos);
        m_textBillboardShader.loadScale(scale);
        m_textBillboardShader.loadGlyphTexture(m_fontAtlas.GetTextureID());

        glBindVertexArray(m_charQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_charQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(GLfloat)), vertices.data(), GL_STREAM_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 4));

        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        m_textBillboardShader.unbind();
        glDepthMask(GL_TRUE);
    }
} // namespace OpenNFS
