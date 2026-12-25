#pragma once

#include "GL/glew.h"

#include <unordered_map>
#include <vector>
#include <string>
#include <string_view>
#include <ft2build.h>
#include FT_FREETYPE_H

namespace OpenNFS {
    class UIFontAtlas {
      public:
        struct CharacterInfo {
            float ax; // advance.x
            float ay; // advance.y
            float bw; // bitmap.width;
            float bh; // bitmap.height;
            float bl; // bitmap_left;
            float bt; // bitmap_top;
            float tx; // x offset of glyph in texture coordinates
            float ty; // y offset of glyph in texture coordinates
        };
        struct CharacterRange {
            uint32_t start;
            uint32_t end;
        };

        explicit UIFontAtlas() = default;
        ~UIFontAtlas();

        // Delete copy operations (we manage OpenGL resources)
        UIFontAtlas(UIFontAtlas const &) = delete;
        UIFontAtlas &operator=(UIFontAtlas const &) = delete;

        // Move operations
        UIFontAtlas(UIFontAtlas &&other) noexcept;
        UIFontAtlas &operator=(UIFontAtlas &&other) noexcept;

        // Interface
        bool Initialise(FT_Library const &ft, std::string const &fontPath, int size = 48);
        // 在执行绘制前预先将整句所需字形全部光栅化并上传至纹理图集，避免边画边写引发 GPU 同步错误
        void EnsureGlyphs(std::string_view utf8Text) const;
        float GetScale() const { return m_scale; }
        float GetCapHeight() const { return m_capHeight; }
        GLuint GetTextureID() const;
        uint32_t GetWidth() const;
        uint32_t GetHeight() const;
        GLuint GetVAO() const;
        GLuint GetVBO() const;
        CharacterInfo GetCharacter(uint32_t charIdx) const;

      private:
        bool InitialiseBitmap(std::string const &path, int size);
        bool InitialiseDynamicTtf(std::string const &path, int size);
        bool RasterizeDynamicGlyph(uint32_t charIdx) const;
        void CreateQuad();

        float m_scale{1.0f};
        float m_capHeight{10.0f};
        GLuint m_fontQuadVAO = 0, m_fontQuadVBO = 0;
        GLuint m_fontAtlasTexture = 0;
        unsigned int m_atlasWidth = 0;
        unsigned int m_atlasHeight = 0;
        mutable std::unordered_map<uint32_t, CharacterInfo> m_characters{};

        // 支持 UTF-8 中英文统一按需动态光栅化（TTF 字体启用）
        FT_Library m_ownedFt{nullptr};
        FT_Face m_ownedFace{nullptr};
        mutable unsigned int m_dynCursorX{2};
        mutable unsigned int m_dynCursorY{2};
        mutable unsigned int m_dynRowH{0};

        constexpr static uint32_t MAX_WIDTH = 2048;
    };
} // namespace OpenNFS
