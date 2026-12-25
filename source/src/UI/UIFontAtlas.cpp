#include "UIFontAtlas.h"
#include "Utf8.h"
#include <algorithm>
#include <cstdlib>
#include <Shared/FFN/BitmapFontReader.h>

#include "g3log/g3log.hpp"

namespace OpenNFS {
    UIFontAtlas::~UIFontAtlas() {
        if (m_ownedFace) {
            FT_Done_Face(m_ownedFace);
            m_ownedFace = nullptr;
        }
        if (m_ownedFt) {
            FT_Done_FreeType(m_ownedFt);
            m_ownedFt = nullptr;
        }
        if (m_fontAtlasTexture != 0) {
            glDeleteTextures(1, &m_fontAtlasTexture);
        }
        if (m_fontQuadVAO != 0) {
            glDeleteVertexArrays(1, &m_fontQuadVAO);
        }
        if (m_fontQuadVBO != 0) {
            glDeleteBuffers(1, &m_fontQuadVBO);
        }
    }

    UIFontAtlas::UIFontAtlas(UIFontAtlas &&other) noexcept
        : m_scale(other.m_scale), m_capHeight(other.m_capHeight),
          m_fontQuadVAO(other.m_fontQuadVAO), m_fontQuadVBO(other.m_fontQuadVBO),
          m_fontAtlasTexture(other.m_fontAtlasTexture), m_atlasWidth(other.m_atlasWidth),
          m_atlasHeight(other.m_atlasHeight), m_characters(std::move(other.m_characters)),
          m_ownedFt(other.m_ownedFt), m_ownedFace(other.m_ownedFace),
          m_dynCursorX(other.m_dynCursorX), m_dynCursorY(other.m_dynCursorY), m_dynRowH(other.m_dynRowH) {
        other.m_fontQuadVAO = 0;
        other.m_fontQuadVBO = 0;
        other.m_fontAtlasTexture = 0;
        other.m_ownedFt = nullptr;
        other.m_ownedFace = nullptr;
    }

    UIFontAtlas &UIFontAtlas::operator=(UIFontAtlas &&other) noexcept {
        if (this != &other) {
            if (m_ownedFace) FT_Done_Face(m_ownedFace);
            if (m_ownedFt) FT_Done_FreeType(m_ownedFt);
            if (m_fontAtlasTexture != 0) glDeleteTextures(1, &m_fontAtlasTexture);
            if (m_fontQuadVAO != 0) glDeleteVertexArrays(1, &m_fontQuadVAO);
            if (m_fontQuadVBO != 0) glDeleteBuffers(1, &m_fontQuadVBO);

            m_scale = other.m_scale;
            m_capHeight = other.m_capHeight;
            m_fontQuadVAO = other.m_fontQuadVAO;
            m_fontQuadVBO = other.m_fontQuadVBO;
            m_fontAtlasTexture = other.m_fontAtlasTexture;
            m_atlasWidth = other.m_atlasWidth;
            m_atlasHeight = other.m_atlasHeight;
            m_characters = std::move(other.m_characters);
            m_ownedFt = other.m_ownedFt;
            m_ownedFace = other.m_ownedFace;
            m_dynCursorX = other.m_dynCursorX;
            m_dynCursorY = other.m_dynCursorY;
            m_dynRowH = other.m_dynRowH;

            other.m_fontQuadVAO = 0;
            other.m_fontQuadVBO = 0;
            other.m_fontAtlasTexture = 0;
            other.m_ownedFt = nullptr;
            other.m_ownedFace = nullptr;
        }
        return *this;
    }

    bool UIFontAtlas::Initialise(FT_Library const & /*ft*/, std::string const &fontPath, int const size) {
        if (fontPath.ends_with(".ffn")) return InitialiseBitmap(fontPath, size);
        return InitialiseDynamicTtf(fontPath, size);
    }

    bool UIFontAtlas::InitialiseDynamicTtf(std::string const &path, int const size) {
        if (FT_Init_FreeType(&m_ownedFt)) {
            LOG(WARNING) << "FREETYPE: Failed to init dynamic FT library for " << path;
            return false;
        }
        if (FT_New_Face(m_ownedFt, path.c_str(), 0, &m_ownedFace)) {
            LOG(WARNING) << "FREETYPE: Failed to load font " << path;
            FT_Done_FreeType(m_ownedFt);
            m_ownedFt = nullptr;
            return false;
        }
        // 使用 2x 超采样像素尺寸光栅化，再按比例缩回设计像素，在 720p/1080p 下中英文均锐利无锯齿
        int const rasterPx = std::clamp(size * 2 + 2, 16, 64);
        FT_Set_Pixel_Sizes(m_ownedFace, 0, rasterPx);
        m_scale = static_cast<float>(size) / static_cast<float>(rasterPx);

        // 大/中号图集使用 2048x2048（仅 4 MiB GL_R8）确保全游戏数千中英文字符永不满槽；小号使用 1024x1024
        unsigned int const dim = (rasterPx >= 24) ? 2048u : 1024u;
        m_atlasWidth = dim;
        m_atlasHeight = dim;
        m_dynCursorX = 2;
        m_dynCursorY = 2;
        m_dynRowH = 0;
        m_characters.clear();

        std::vector<uint8_t> zeros(static_cast<size_t>(m_atlasWidth) * m_atlasHeight, 0);
        GLint prevActive = GL_TEXTURE0;
        GLint prevTex = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActive);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

        glGenTextures(1, &m_fontAtlasTexture);
        glBindTexture(GL_TEXTURE_2D, m_fontAtlasTexture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, static_cast<GLsizei>(m_atlasWidth), static_cast<GLsizei>(m_atlasHeight),
                     0, GL_RED, GL_UNSIGNED_BYTE, zeros.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));
        glActiveTexture(static_cast<GLenum>(prevActive));

        // 预载完整 ASCII 32..126 及基准汉字，其余简体汉字与符号在绘制前整句预光栅化上传
        for (uint32_t c = 32; c <= 126; ++c) {
            RasterizeDynamicGlyph(c);
        }
        RasterizeDynamicGlyph(0x4E2D); // '中'
        if (m_characters.contains('H')) {
            m_capHeight = m_characters['H'].bt;
        } else if (m_characters.contains(0x4E2D)) {
            m_capHeight = m_characters[0x4E2D].bt;
        } else {
            m_capHeight = static_cast<float>(rasterPx) * 0.72f;
        }

        LOG(INFO) << "Unified UTF-8 font atlas ready: " << path << " (" << m_atlasWidth << "x" << m_atlasHeight
                  << ", rasterPx=" << rasterPx << ", capH=" << m_capHeight << ")";
        CreateQuad();
        return true;
    }

    void UIFontAtlas::EnsureGlyphs(std::string_view utf8Text) const {
        if (!m_ownedFace || !m_fontAtlasTexture) return;
        std::string_view rem = utf8Text;
        while (!rem.empty()) {
            uint32_t const cp = NextUtf8CodePoint(rem);
            if (!m_characters.contains(cp)) {
                RasterizeDynamicGlyph(cp);
            }
        }
    }

    bool UIFontAtlas::RasterizeDynamicGlyph(uint32_t const charIdx) const {
        if (!m_ownedFace || !m_fontAtlasTexture) return false;
        if (m_characters.contains(charIdx)) return true;

        FT_UInt const glyphIndex = FT_Get_Char_Index(m_ownedFace, charIdx);
        if (glyphIndex == 0 && charIdx != ' ') return false;
        if (FT_Load_Glyph(m_ownedFace, glyphIndex, FT_LOAD_RENDER)) return false;

        FT_GlyphSlot const g = m_ownedFace->glyph;
        unsigned int const bw = g->bitmap.width;
        unsigned int const bh = g->bitmap.rows;

        CharacterInfo info{};
        info.ax = static_cast<float>(g->advance.x >> 6);
        info.ay = static_cast<float>(g->advance.y >> 6);
        info.bw = static_cast<float>(bw);
        info.bh = static_cast<float>(bh);
        info.bl = static_cast<float>(g->bitmap_left);
        info.bt = static_cast<float>(g->bitmap_top);

        if (bw > 0 && bh > 0 && g->bitmap.buffer) {
            constexpr unsigned int kPad = 3;
            if (m_dynCursorX + bw + kPad >= m_atlasWidth) {
                m_dynCursorX = 2;
                m_dynCursorY += m_dynRowH + kPad;
                m_dynRowH = 0;
            }
            if (m_dynCursorY + bh + kPad >= m_atlasHeight) {
                return false;
            }
            std::vector<uint8_t> tight(static_cast<size_t>(bw) * bh, 0);
            int const pitch = g->bitmap.pitch;
            for (unsigned int r = 0; r < bh; ++r) {
                unsigned int const srcRow = (pitch >= 0) ? r : (bh - 1 - r);
                uint8_t const *src = g->bitmap.buffer + static_cast<std::ptrdiff_t>(srcRow) * std::abs(pitch);
                std::copy_n(src, bw, tight.data() + static_cast<size_t>(r) * bw);
            }

            GLint prevActive = GL_TEXTURE0;
            GLint prevTex = 0;
            glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActive);
            glActiveTexture(GL_TEXTURE0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

            glBindTexture(GL_TEXTURE_2D, m_fontAtlasTexture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
            glTexSubImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(m_dynCursorX), static_cast<GLint>(m_dynCursorY),
                            static_cast<GLsizei>(bw), static_cast<GLsizei>(bh), GL_RED, GL_UNSIGNED_BYTE, tight.data());

            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));
            glActiveTexture(static_cast<GLenum>(prevActive));

            info.tx = static_cast<float>(m_dynCursorX) / static_cast<float>(m_atlasWidth);
            info.ty = static_cast<float>(m_dynCursorY) / static_cast<float>(m_atlasHeight);
            m_dynCursorX += bw + kPad;
            m_dynRowH = std::max(m_dynRowH, bh);
        }
        m_characters.emplace(charIdx, info);
        return true;
    }

    bool UIFontAtlas::InitialiseBitmap(std::string const &path, int size) {
        try {
            auto const font = LibOpenNFS::Shared::LoadBitmapFont(path);
            m_atlasWidth = font.width;
            m_atlasHeight = font.height;
            m_scale = size / font.baseline;
            glActiveTexture(GL_TEXTURE0);
            glGenTextures(1, &m_fontAtlasTexture);
            glBindTexture(GL_TEXTURE_2D, m_fontAtlasTexture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, font.width, font.height, 0, GL_RED, GL_UNSIGNED_BYTE, font.coverage.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glBindTexture(GL_TEXTURE_2D, 0);
            for (auto const &glyph : font.glyphs) {
                m_characters[glyph.code] = {float(glyph.advance), 0, float(glyph.width), float(glyph.height),
                    float(glyph.left), font.baseline - glyph.top, float(glyph.x) / font.width, float(glyph.y) / font.height};
            }
            if (m_characters.contains('H')) m_capHeight = m_characters['H'].bt;
            else if (m_characters.contains('h')) m_capHeight = m_characters['h'].bt;
            else m_capHeight = font.baseline;
            CreateQuad();
            return true;
        } catch (std::exception const &e) {
            LOG(WARNING) << e.what();
            return false;
        }
    }

    void UIFontAtlas::CreateQuad() {
        glGenVertexArrays(1, &m_fontQuadVAO);
        glGenBuffers(1, &m_fontQuadVBO);
        glBindVertexArray(m_fontQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_fontQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * 6 * 4 * 64, nullptr, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    GLuint UIFontAtlas::GetTextureID() const { return m_fontAtlasTexture; }
    uint32_t UIFontAtlas::GetWidth() const { return m_atlasWidth; }
    uint32_t UIFontAtlas::GetHeight() const { return m_atlasHeight; }
    GLuint UIFontAtlas::GetVAO() const { return m_fontQuadVAO; }
    GLuint UIFontAtlas::GetVBO() const { return m_fontQuadVBO; }

    UIFontAtlas::CharacterInfo UIFontAtlas::GetCharacter(uint32_t const charIdx) const {
        if (auto it = m_characters.find(charIdx); it != m_characters.end())
            return it->second;
        if (m_ownedFace && RasterizeDynamicGlyph(charIdx)) {
            return m_characters.at(charIdx);
        }
        if (charIdx >= 'A' && charIdx <= 'Z') {
            uint32_t const lower = charIdx + ('a' - 'A');
            if (auto it = m_characters.find(lower); it != m_characters.end()) return it->second;
        }
        if (auto it = m_characters.find('?'); it != m_characters.end()) return it->second;
        if (auto it = m_characters.find(' '); it != m_characters.end()) return it->second;
        static CharacterInfo const empty{};
        return empty;
    }
} // namespace OpenNFS
