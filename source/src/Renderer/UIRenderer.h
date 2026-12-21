#pragma once

#include <GL/glew.h>
#include <ft2build.h>
#include <glm/glm.hpp>
#include FT_FREETYPE_H

#include "../UI/UIFont.h"
#include "../UI/UIFontAtlas.h"
#include "../UI/UIResource.h"
#include "Shaders/UIShader.h"
#include "Shaders/UIShapeShader.h"
#include "Shaders/UITextShader.h"

namespace OpenNFS {
    class UIButton;
    class UISlider;
    class UIDropdown;
    class UITextField;
    class UIImage;
    class UIShape;

    class UIRenderer {
      public:
        explicit UIRenderer(std::map<std::string, UIFontAtlas> const &atlases,
                            std::map<std::string, UIResource> const *images = nullptr);
        ~UIRenderer();

        // Interface
        void BeginRenderPass();
        static void EndRenderPass();
        void RenderBackdrop(UIResource const &bgResource) const;

        // Per-UI Element render calls
        void RenderSlider(UISlider const *slider) const;
        void RenderButton(UIButton const *button) const;
        void RenderDropdown(UIDropdown const *dropdown) const;
        void RenderDropdownPopup(UIDropdown const *dropdown) const;
        void RenderTextField(UITextField const *textField) const;
        void RenderImage(UIImage const *image) const;
        void RenderShape(UIShape const *shape) const;

      private:
        // Rendering Primitives
        UIFontAtlas const *ResolveAtlas(std::string const &fontName, std::string const &localizedText) const;
        float MeasureTextWidth(std::string const &localizedText, UIFontAtlas const &atlas, GLfloat scale) const;
        float CenteredBaselineY(float boxY, float boxH, float boxScale, float visualCenterRatio,
                                std::string const &fontName, std::string const &localizedText, float textScale) const;
        void RenderText(std::string const &text, std::string const &fontName, GLint layer, GLfloat x, GLfloat y, GLfloat scale,
                        glm::vec4 colour, bool isButtonText) const;
        void RenderResource(UIResource const &resource, GLint layer, GLfloat x, GLfloat y, GLfloat scale) const;
        void RenderResource(UIResource const &resource, GLint layer, GLfloat x, GLfloat y, GLfloat width, GLfloat height,
                            GLfloat scale, glm::vec4 uv = {0, 0, 1, 1}) const;
        void RenderResourceSlicedH(UIResource const &resource, GLint layer, GLfloat x, GLfloat y, GLfloat width, GLfloat height,
                                   GLfloat scale, GLfloat sliceLeftPx, GLfloat sliceRightPx) const;

        std::map<std::string, UIFontAtlas> const &m_fontAtlases;
        std::map<std::string, UIResource> const *m_images{nullptr};
        GLuint m_menuQuadVAO, m_menuQuadVBO;
        GLuint m_shapeVAO, m_shapeVBO;
        glm::mat4 m_projectionMatrix{};

        // Render shaders
        UITextShader m_fontShader;
        UIShader m_uiShader;
        UIShapeShader m_uiShapeShader;
    };
} // namespace OpenNFS
