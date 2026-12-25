#include "../UI/Utf8.h"
#include "../Util/Localization.h"
#include "UIRenderer.h"

#include "../UI/UIButton.h"
#include "../UI/UIDropdown.h"
#include "../UI/UIImage.h"
#include "../UI/UIShape.h"
#include "../UI/UISlider.h"
#include "../UI/UITextField.h"

#include <algorithm>
#include <cmath>
#include <freetype/freetype.h>
#include <glm/gtc/matrix_transform.hpp>

namespace OpenNFS {
    UIRenderer::UIRenderer(std::map<std::string, UIFontAtlas> const &atlases,
                           std::map<std::string, UIResource> const *images)
        : m_fontAtlases(atlases), m_images(images) {
        // Configure VAO/VBO for menu texture quads
        glGenVertexArrays(1, &m_menuQuadVAO);
        glGenBuffers(1, &m_menuQuadVBO);
        glBindVertexArray(m_menuQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_menuQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * 6 * 4, nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), nullptr);

        // Reset state
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        // Configure VAO/VBO for shape primitives (variable vertex counts so dynamic)
        glGenVertexArrays(1, &m_shapeVAO);
        glGenBuffers(1, &m_shapeVBO);
        glBindVertexArray(m_shapeVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_shapeVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * 4 * 3 * 64, nullptr, GL_DYNAMIC_DRAW); // pre-alloc for up to 64 triangles
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), nullptr);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    UIRenderer::~UIRenderer() {
        m_fontShader.cleanup();
        m_uiShader.cleanup();
        m_uiShapeShader.cleanup();
        glDeleteVertexArrays(1, &m_menuQuadVAO);
        glDeleteBuffers(1, &m_menuQuadVBO);
        glDeleteVertexArrays(1, &m_shapeVAO);
        glDeleteBuffers(1, &m_shapeVBO);
    }

    void UIRenderer::BeginRenderPass() {
        m_projectionMatrix = glm::ortho(0.0f, static_cast<float>(Config::get().resX), 0.0f, static_cast<float>(Config::get().resY));
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Allow for hot reload of shaders
        m_uiShader.HotReload();
        m_fontShader.HotReload();
    }

    void UIRenderer::EndRenderPass() {
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }

    void UIRenderer::RenderBackdrop(UIResource const &bgResource) const {
        float const resX = static_cast<float>(Config::get().resX);
        float const resY = static_cast<float>(Config::get().resY);
        if (resX <= 0.f || resY <= 0.f) return;
        // 16:9 宽屏原生展开后仅填充底层深海暗蓝防闪白，彻底告别旧 4:3 左右黑边遮罩与硬边蓝线
        UIShape const fullDark(ShapeType::Rectangle, {0.008f, 0.015f, 0.045f, 1.f}, resX, resY, 1.f, 200, {0.f, 0.f});
        RenderShape(&fullDark);
        (void)bgResource;
    }

    UIFontAtlas const *UIRenderer::ResolveAtlas(std::string const &fontName, std::string const & /*localizedText*/) const {
        // 全游戏菜单中英文统一路由至同源高清 zh_cn.ttf 共享 3 档矢量图集（标题 / 正文 / 小字）
        std::string key = "Menu";
        if (fontName == "MenuTitle" || fontName == "ModernTitle" || fontName == "MenuTitleZH") {
            key = "MenuTitle";
        } else if (fontName == "ModernSmall" || fontName == "SmallZH") {
            key = "ModernSmall";
        }
        if (auto it = m_fontAtlases.find(key); it != m_fontAtlases.end()) return &it->second;
        if (auto it = m_fontAtlases.find(fontName); it != m_fontAtlases.end()) return &it->second;
        if (!m_fontAtlases.empty()) return &m_fontAtlases.begin()->second;
        return nullptr;
    }

    float UIRenderer::MeasureTextWidth(std::string const &localizedText, UIFontAtlas const &atlas, GLfloat const scale) const {
        atlas.EnsureGlyphs(localizedText);
        float width = 0.f;
        float const s = scale * atlas.GetScale();
        std::string_view rem = localizedText;
        while (!rem.empty()) {
            auto const cp = NextUtf8CodePoint(rem);
            width += atlas.GetCharacter(cp).ax * s;
        }
        return width;
    }

    float UIRenderer::CenteredBaselineY(float const boxY, float const boxH, float const boxScale, float const visualCenterRatio,
                                        std::string const &fontName, std::string const &localizedText, float const textScale) const {
        float const centerY = boxY + boxH * boxScale * visualCenterRatio;
        auto const *atlas = ResolveAtlas(fontName, localizedText);
        if (!atlas) return centerY;
        float const capH = atlas->GetCapHeight() * (boxScale * textScale * atlas->GetScale());
        return centerY - capH * 0.48f;
    }

    void UIRenderer::RenderSlider(UISlider const *slider) const {
        bool const active = slider->hovered || slider->focused || slider->dragging;
        // 优先使用 1999 原版 mmnu.qfs 金属滑槽 (BkNo/BkHi) + 青白发光滑块头 (SlNo/SlGl)
        if (m_images) {
            auto itBg = m_images->find(active ? "nfs4SliderBgHi" : "nfs4SliderBg");
            auto itKnob = m_images->find(active ? "nfs4SliderKnobHi" : "nfs4SliderKnob");
            if (itBg != m_images->end() && itBg->second.textureID && itKnob != m_images->end() && itKnob->second.textureID) {
                // 使用水平三段切片绘制原版 BkNo/BkHi (459x22)：左胶囊+左箭头(0..176)与右箭头(432..459) 1:1 零拉伸，只无缝拉长中间金属滑轨
                constexpr float kSliderLeftSlice = 176.f;
                constexpr float kSliderRightSlice = 27.f;
                RenderResourceSlicedH(itBg->second, static_cast<GLint>(slider->layer),
                                      slider->location.x, slider->location.y, slider->size.x, slider->size.y, slider->scale,
                                      kSliderLeftSlice, kSliderRightSlice);
                float const centerRatio = itBg->second.visualCenterRatio;
                // 左侧胶囊标题区，严格按可视本体垂直中心绝对居中
                glm::vec4 const txtCol = active ? glm::vec4(1.0f, 0.96f, 0.48f, 1.0f) : slider->colour;
                std::string label;
                if (slider->id == "cameraFov") {
                    int const deg = static_cast<int>(std::lround(55.f + slider->value * 35.f));
                    label = slider->text + " " + std::to_string(deg) + " deg";
                } else {
                    label = slider->text + " " + std::to_string(static_cast<int>(std::lround(slider->value * 100))) + "%";
                }
                std::string const locLabel = Loc::TranslateUI(label);
                float const textY = CenteredBaselineY(slider->location.y, slider->size.y, slider->scale, centerRatio,
                                                      slider->fontName, locLabel, slider->textScale);
                RenderText(locLabel, slider->fontName, static_cast<GLint>(slider->layer),
                           slider->location.x + 16.f * slider->scale, textY,
                           slider->scale * slider->textScale, txtCol, true);
                // 右侧金属滑轨区：按三段 1:1 真实几何宽度定位，无论宽屏拉长到多少像素都不跑偏
                float const knobW = active ? 24.f : 20.f;
                float const knobH = active ? 18.f : 13.f;
                float const bgTexH = std::max(1.f, static_cast<float>(itBg->second.height));
                float const aspectKeep = slider->size.y / bgTexH;
                float const leftCapW = kSliderLeftSlice * aspectKeep;
                float const rightCapW = kSliderRightSlice * aspectKeep;
                float const trackStart = (slider->size.x > leftCapW + rightCapW + knobW) ? (leftCapW + 2.f) : (slider->size.x * 0.375f);
                float const trackSpan = (slider->size.x > leftCapW + rightCapW + knobW)
                                            ? (slider->size.x - leftCapW - rightCapW - knobW - 4.f)
                                            : (slider->size.x * 0.545f - knobW);
                float const knobX = slider->location.x + (trackStart + trackSpan * std::clamp(slider->value, 0.f, 1.f)) * slider->scale;
                float const knobY = slider->location.y + (slider->size.y * centerRatio - knobH * 0.5f) * slider->scale;
                RenderResource(itKnob->second, static_cast<GLint>(slider->layer), knobX, knobY, knobW, knobH, slider->scale);
                return;
            }
        }
        auto const accent = active ? slider->hoverColour : slider->accent;
        auto const label = slider->text + ": " + std::to_string(static_cast<int>(std::lround(slider->value * 100))) + "%";
        RenderText(label, slider->fontName, slider->layer, slider->location.x,
                   slider->location.y + slider->size.y * slider->scale, slider->scale * slider->textScale,
                   slider->colour, true);
        auto const origin = slider->location + glm::vec2(0, 6 * slider->scale);
        UIShape const rail(ShapeType::Rectangle, {0.16f, 0.19f, 0.25f, 1.f}, slider->size.x, 3,
                           slider->scale, slider->layer, origin);
        UIShape const fill(ShapeType::Rectangle, accent, slider->size.x * slider->value, 3,
                           slider->scale, slider->layer, origin);
        UIShape const thumb(ShapeType::Rectangle, accent, 6, 13, slider->scale, slider->layer,
                            origin + glm::vec2((slider->size.x * slider->value - 3) * slider->scale, -5 * slider->scale));
        RenderShape(&rail);
        RenderShape(&fill);
        RenderShape(&thumb);
    }

    void UIRenderer::RenderButton(UIButton const *button) const {
        bool const active = (button->focused || button->hovered || button->selected) && button->enabled;
        auto const &resource = active && button->hoverResource ? *button->hoverResource : button->resource;
        bool const isSwatch = button->id.starts_with("swatch");
        bool const isBottomBarSlot = !isSwatch && button->textOffset.x <= 0.5f && button->textOffset.y <= 0.5f;

        if (!resource.textureID) {
            if (isSwatch) {
                glm::vec4 const border = active ? glm::vec4(1.0f, 0.88f, 0.32f, 1.0f)
                                                : glm::vec4(0.32f, 0.56f, 0.88f, 0.85f);
                UIShape const outline(ShapeType::Rectangle, border, button->size.x + 2, button->size.y + 2,
                                      button->scale, button->layer, button->location - glm::vec2(1 * button->scale));
                RenderShape(&outline);
                UIShape const background(ShapeType::Rectangle, button->backgroundColour, button->size.x, button->size.y,
                                         button->scale, button->layer, button->location);
                RenderShape(&background);
            } else if (!isBottomBarSlot && button->backgroundColour.a > 0.01f) {
                UIShape const background(ShapeType::Rectangle, button->backgroundColour, button->size.x, button->size.y,
                                         button->scale, button->layer, button->location);
                RenderShape(&background);
            }
        } else {
            if (button->backgroundColour.a > 0) {
                UIShape const background(ShapeType::Rectangle, button->backgroundColour, button->size.x, button->size.y,
                                         button->scale, button->layer, button->location);
                RenderShape(&background);
            }
            RenderResource(resource, static_cast<GLint>(button->layer), button->location.x, button->location.y,
                           button->size.x, button->size.y, button->scale);
        }

        if (button->text.empty()) return;
        std::string const locText = Loc::TranslateUI(button->text);
        auto const txtCol = button->enabled ? (active ? button->textHoverColour : button->textColour)
                                            : glm::vec4(0.45f, 0.52f, 0.64f, 0.85f);
        float const vRatio = resource.textureID ? resource.visualCenterRatio : 0.50f;
        float effTextScale = button->textScale;
        float textX = button->location.x + button->textOffset.x;
        // 底部三联槽按钮自动水平+垂直绝对居中；所有按钮增加长文自适应微缩，确保大字号清晰且绝不溢框
        if (auto const *atlas = ResolveAtlas(button->fontName, locText)) {
            if (isBottomBarSlot) {
                float const padL = (button->size.x >= 145.f) ? 14.f : 12.f;
                float const padR = (button->size.x >= 145.f) ? 12.f : 8.f;
                float const usableW = std::max(28.f, button->size.x - padL - padR);
                float const availPx = usableW * button->scale;
                float tw = MeasureTextWidth(locText, *atlas, button->scale * effTextScale);
                if (tw > availPx) {
                    effTextScale *= std::max(0.72f, availPx / tw);
                    tw = MeasureTextWidth(locText, *atlas, button->scale * effTextScale);
                }
                textX = button->location.x + padL * button->scale + (availPx - tw) * 0.5f;
            } else {
                float const availPx = std::max(24.f, button->size.x * button->scale - button->textOffset.x - 10.f * button->scale);
                float const tw = MeasureTextWidth(locText, *atlas, button->scale * effTextScale);
                if (tw > availPx) {
                    effTextScale *= std::max(0.72f, availPx / tw);
                }
            }
        }
        float const textY = CenteredBaselineY(button->location.y, button->size.y, button->scale, vRatio,
                                              button->fontName, locText, effTextScale);
        RenderText(locText, button->fontName, static_cast<GLint>(button->layer), textX, textY,
                   button->scale * effTextScale, txtCol, true);
    }

    void UIRenderer::RenderDropdown(UIDropdown const *dropdown) const {
        if (!dropdown->isVisible) return;
        bool const active = dropdown->enabled && (dropdown->hovered || dropdown->focused || dropdown->isOpened);
        auto const &resource = active && dropdown->hoverResource ? *dropdown->hoverResource : dropdown->resource;
        if (resource.textureID) {
            RenderResource(resource, dropdown->layer, dropdown->location.x, dropdown->location.y,
                           dropdown->size.x, dropdown->size.y, dropdown->scale);
        } else {
            glm::vec4 const border = active ? glm::vec4(1.0f, 0.84f, 0.30f, 0.98f)
                                            : glm::vec4(0.24f, 0.54f, 0.92f, 0.68f);
            glm::vec4 const fill = active ? glm::vec4(0.11f, 0.30f, 0.58f, 0.92f)
                                          : glm::vec4(0.05f, 0.14f, 0.30f, 0.82f);
            UIShape const outline(ShapeType::Rectangle, border, dropdown->size.x + 2, dropdown->size.y + 2,
                                  dropdown->scale, dropdown->layer, dropdown->location - glm::vec2(1 * dropdown->scale));
            RenderShape(&outline);
            UIShape const box(ShapeType::Rectangle, fill, dropdown->size.x, dropdown->size.y,
                              dropdown->scale, dropdown->layer, dropdown->location);
            RenderShape(&box);
        }
        auto const colour = !dropdown->enabled ? glm::vec4(0.42f, 0.48f, 0.60f, 1)
                                               : (active ? dropdown->textHoverColour : dropdown->textColour);
        auto const rawLabel = dropdown->selectedEntry >= 0 && dropdown->selectedEntry < static_cast<int>(dropdown->entries.size())
                                  ? dropdown->entries[dropdown->selectedEntry] : dropdown->text;
        std::string const locLabel = Loc::TranslateUI(rawLabel);
        float const vRatio = resource.textureID ? resource.visualCenterRatio : 0.50f;
        float effTextScale = dropdown->textScale;
        if (auto const *atlas = ResolveAtlas(dropdown->fontName, locLabel)) {
            float const rightGuard = resource.textureID ? 25.f : 12.f;
            float const availPx = std::max(24.f, dropdown->size.x * dropdown->scale - dropdown->textOffset.x - rightGuard * dropdown->scale);
            float const tw = MeasureTextWidth(locLabel, *atlas, dropdown->scale * effTextScale);
            if (tw > availPx) {
                effTextScale *= std::max(0.72f, availPx / tw);
            }
        }
        float const textY = CenteredBaselineY(dropdown->location.y, dropdown->size.y, dropdown->scale, vRatio,
                                              dropdown->fontName, locLabel, effTextScale);
        RenderText(locLabel, dropdown->fontName, dropdown->layer, dropdown->location.x + dropdown->textOffset.x,
                   textY, dropdown->scale * effTextScale, colour, true);
        if (dropdown->showArrow) RenderText(dropdown->isOpened ? "v" : ">", dropdown->fontName, dropdown->layer,
                   dropdown->location.x + (dropdown->size.x - 22) * dropdown->scale,
                   textY, dropdown->scale * effTextScale,
                   active ? glm::vec4(1.0f, 0.85f, 0.30f, 1.0f) : colour, true);
    }

    void UIRenderer::RenderDropdownPopup(UIDropdown const *dropdown) const {
        if (!dropdown->isOpened || !dropdown->enabled || !dropdown->isVisible) return;
        if (dropdown->popupBorderColour.a > 0) {
            UIShape const border(ShapeType::Rectangle, dropdown->popupBorderColour, dropdown->entryWidth + 2,
                                 dropdown->entryHeight * dropdown->visibleRows + 2, dropdown->scale, 0,
                                 dropdown->popupLocation - glm::vec2(dropdown->scale));
            RenderShape(&border);
        }
        UIShape const panel(ShapeType::Rectangle, dropdown->popupColour, dropdown->entryWidth,
                            dropdown->entryHeight * dropdown->visibleRows, dropdown->scale, 0, dropdown->popupLocation);
        RenderShape(&panel);
        for (int row = 0; row < dropdown->visibleRows; ++row) {
            int const index = dropdown->firstVisible + row;
            auto const position = dropdown->EntryLocation(index);
            if (index == dropdown->highlighted && dropdown->popupHighlightColour.a > 0) {
                UIShape const highlight(ShapeType::Rectangle, dropdown->popupHighlightColour, dropdown->entryWidth,
                                        dropdown->entryHeight, dropdown->scale, 0, position);
                RenderShape(&highlight);
            }
            auto const colour = index == dropdown->highlighted ? dropdown->textHoverColour : dropdown->originalTextColour;
            std::string const locEntry = Loc::TranslateUI(dropdown->entries[index]);
            float effEntryScale = dropdown->textScale;
            if (auto const *atlas = ResolveAtlas(dropdown->fontName, locEntry)) {
                float const availPx = std::max(28.f, (dropdown->entryWidth - 22.f) * dropdown->scale);
                float const tw = MeasureTextWidth(locEntry, *atlas, dropdown->scale * effEntryScale);
                if (tw > availPx) {
                    effEntryScale *= std::max(0.72f, availPx / tw);
                }
            }
            float const rowY = CenteredBaselineY(position.y, dropdown->entryHeight, dropdown->scale, 0.50f,
                                                 dropdown->fontName, locEntry, effEntryScale);
            RenderText(locEntry, dropdown->fontName, 0, position.x + 12.f * dropdown->scale,
                       rowY, dropdown->scale * effEntryScale, colour, true);
        }
        if (dropdown->visibleRows < static_cast<int>(dropdown->entries.size()) && dropdown->popupBorderColour.a > 0) {
            float const height = dropdown->entryHeight * dropdown->visibleRows;
            float const thumbHeight = height * dropdown->visibleRows / dropdown->entries.size();
            float const offset = (height - thumbHeight) * dropdown->firstVisible /
                                 (dropdown->entries.size() - dropdown->visibleRows);
            UIShape const thumb(ShapeType::Rectangle, dropdown->popupBorderColour, 3, thumbHeight,
                                dropdown->scale, 0, dropdown->popupLocation +
                                glm::vec2((dropdown->entryWidth - 4) * dropdown->scale, (height - thumbHeight - offset) * dropdown->scale));
            RenderShape(&thumb);
        }
    }

    void UIRenderer::RenderTextField(UITextField const *textField) const {
        RenderText(textField->text, textField->fontName, static_cast<GLint>(textField->layer), textField->location.x, textField->location.y,
                   textField->scale, textField->textColour, false);
    }

    void UIRenderer::RenderImage(UIImage const *image) const {
        if (!image->resource.textureID) return;
        float const width = image->size.x > 0 ? image->size.x : image->resource.width;
        float const height = image->size.y > 0 ? image->size.y : image->resource.height;
        if (image->sliceLeft > 0.f || image->sliceRight > 0.f) {
            RenderResourceSlicedH(image->resource, static_cast<GLint>(image->layer), image->location.x, image->location.y,
                                  width, height, image->scale, image->sliceLeft, image->sliceRight);
            return;
        }
        if (image->contain && width > 0 && height > 0 && image->resource.width > 0 && image->resource.height > 0) {
            float const sourceAspect = float(image->resource.width) / float(image->resource.height);
            float const targetAspect = width / height;
            float drawW = width;
            float drawH = height;
            if (sourceAspect > targetAspect) {
                drawH = width / sourceAspect;
            } else {
                drawW = height * sourceAspect;
            }
            float const drawX = image->location.x + (width - drawW) * 0.5f * image->scale;
            float const drawY = image->location.y + (height - drawH) * 0.5f * image->scale;
            RenderResource(image->resource, static_cast<GLint>(image->layer), drawX, drawY,
                           drawW, drawH, image->scale, image->srcUv);
            return;
        }
        glm::vec4 uv = image->srcUv;
        if (image->cover && width > 0 && height > 0) {
            float const sourceAspect = float(image->resource.width) / image->resource.height;
            float const targetAspect = width / height;
            if (sourceAspect > targetAspect) {
                float const crop = targetAspect / sourceAspect;
                uv.x = (1 - crop) / 2; uv.z = 1 - uv.x;
            } else {
                float const crop = sourceAspect / targetAspect;
                uv.y = (1 - crop) / 2; uv.w = 1 - uv.y;
            }
        }
        RenderResource(image->resource, static_cast<GLint>(image->layer), image->location.x, image->location.y,
                       width, height, image->scale, uv);
    }

    void UIRenderer::RenderShape(UIShape const *shape) const {
        CHECK_F(shape->layer <= 200, "Layer: %d is outside of range 0-200", shape->layer);

        float const x = shape->location.x;
        float const y = shape->location.y;
        float const w = shape->width * shape->scale;
        float const h = shape->height * shape->scale;

        std::vector<GLfloat> vertices;

        switch (shape->shapeType) {
        case ShapeType::Graph: {
            auto segment = [&](glm::vec2 a, glm::vec2 b) {
                glm::vec2 const delta = b - a;
                if (glm::dot(delta, delta) == 0.f) return;
                glm::vec2 const side = glm::normalize(glm::vec2(-delta.y, delta.x)) * shape->scale;
                for (auto const point : {a + side, a - side, b - side, a + side, b - side, b + side})
                    vertices.insert(vertices.end(), {point.x, point.y, 0.f, 0.f});
            };
            segment({x, y}, {x + w, y});
            segment({x, y}, {x, y + h});
            for (size_t i = 1; i < shape->samples.size(); ++i) {
                float const previous = shape->samples[i - 1], current = shape->samples[i];
                if (!std::isfinite(previous) || !std::isfinite(current)) continue;
                float const step = w / float(shape->samples.size() - 1);
                segment({x + float(i - 1) * step, y + std::clamp(previous, 0.f, 1.f) * h},
                        {x + float(i) * step, y + std::clamp(current, 0.f, 1.f) * h});
            }
            break;
        }
        case ShapeType::Rectangle:
            vertices = {
                x,     y + h, 0.f, 1.f,
                x,     y,     0.f, 0.f,
                x + w, y,     1.f, 0.f,
                x,     y + h, 0.f, 1.f,
                x + w, y,     1.f, 0.f,
                x + w, y + h, 1.f, 1.f,
            };
            break;

        case ShapeType::Triangle: {
            // Isosceles triangle: apex at top-center, base at bottom
            float const cx = x + w * 0.5f;
            vertices = {
                cx,    y + h, 0.f, 0.f, // apex
                x,     y,     0.f, 0.f, // bottom-left
                x + w, y,     0.f, 0.f, // bottom-right
            };
            break;
        }

        case ShapeType::Circle: {
            // Triangle fan: width is treated as the diameter, height is ignored
            float const cx = x + w * 0.5f;
            float const cy = y + w * 0.5f;
            float const r  = w * 0.5f;
            constexpr int segments  = 36;
            vertices.reserve(segments * 3 * 4);
            for (int i = 0; i < segments; ++i) {
                float const a0 = static_cast<float>(i) / segments * glm::two_pi<float>();
                float const a1 = static_cast<float>(i + 1) / segments * glm::two_pi<float>();
                // center
                vertices.insert(vertices.end(), {cx, cy, 0.f, 0.f});
                // edge vertex 0
                vertices.insert(vertices.end(), {cx + r * std::cos(a0), cy + r * std::sin(a0), 0.f, 0.f});
                // edge vertex 1
                vertices.insert(vertices.end(), {cx + r * std::cos(a1), cy + r * std::sin(a1), 0.f, 0.f});
            }
            break;
        }
        }

        m_uiShapeShader.use();
        m_uiShapeShader.loadLayer(static_cast<GLint>(shape->layer));
        m_uiShapeShader.loadColour(shape->colour);
        m_uiShapeShader.loadFill(shape->fill);
        m_uiShapeShader.loadProjectionMatrix(m_projectionMatrix);

        glBindVertexArray(m_shapeVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_shapeVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(GLfloat)), vertices.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 4));
        glBindVertexArray(0);

        m_uiShapeShader.unbind();
    }

    void UIRenderer::RenderText(std::string const &text, std::string const &fontName, GLint const layer, GLfloat x, GLfloat const y,
                                GLfloat scale, glm::vec4 const colour, bool isButtonText) const {
        CHECK_F(layer >= 0 && layer <= 200, "Layer: %d is outside of range 0-200", layer);
        if (text.empty()) return;

        std::string const localized = Loc::TranslateUI(text);
        auto const *atlasPtr = ResolveAtlas(fontName, localized);
        if (!atlasPtr) {
            LOG(WARNING) << "Font not found: " << fontName << ", skipping text render";
            return;
        }
        UIFontAtlas const &atlas = *atlasPtr;
        // 必须在绑定着色器和触发任何 DrawCall 之前完成整句字符的光栅化与纹理上传，
        // 彻底杜绝真机 GPU 上边画边改纹理引发的花字/乱码/写后读同步异常
        atlas.EnsureGlyphs(localized);
        scale *= atlas.GetScale();

        float const invW = 1.0f / static_cast<float>(std::max(1u, atlas.GetWidth()));
        float const invH = 1.0f / static_cast<float>(std::max(1u, atlas.GetHeight()));

        std::vector<GLfloat> vertices;
        vertices.reserve(localized.size() * 24);

        std::string_view remaining = localized;
        while (!remaining.empty()) {
            auto const ch_idx = NextUtf8CodePoint(remaining);
            auto const &ch = atlas.GetCharacter(ch_idx);

            if (ch.bw == 0 || ch.bh == 0) {
                x += ch.ax * scale;
                continue;
            }

            GLfloat const xpos = x + ch.bl * scale;
            GLfloat const ypos = y - (ch.bh - ch.bt) * scale;
            GLfloat const w = ch.bw * scale;
            GLfloat const h = ch.bh * scale;

            GLfloat const tx = ch.tx;
            GLfloat const ty = ch.ty;
            GLfloat const tx2 = tx + ch.bw * invW;
            GLfloat const ty2 = ty + ch.bh * invH;

            vertices.insert(vertices.end(), {
                xpos,     ypos + h, tx,  ty,
                xpos,     ypos,     tx,  ty2,
                xpos + w, ypos,     tx2, ty2,
                xpos,     ypos + h, tx,  ty,
                xpos + w, ypos,     tx2, ty2,
                xpos + w, ypos + h, tx2, ty,
            });
            x += ch.ax * scale;
        }

        if (vertices.empty()) return;

        m_fontShader.use();
        m_fontShader.loadLayer(layer, isButtonText);
        m_fontShader.loadColour(colour);
        m_fontShader.loadProjectionMatrix(m_projectionMatrix);
        m_fontShader.loadGlyphTexture(atlas.GetTextureID());

        glBindVertexArray(atlas.GetVAO());
        glBindBuffer(GL_ARRAY_BUFFER, atlas.GetVBO());
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(GLfloat)), vertices.data(), GL_STREAM_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 4));
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);

        m_fontShader.unbind();
    }

    void UIRenderer::RenderResource(UIResource const &resource, GLint const layer, GLfloat const x, GLfloat const y,
                                    GLfloat const scale) const {
        // TODO: Actually implement this rescaling scaling properly
        constexpr float ratioX = 1.0f; // (float) resource.width / Config::get().resX;
        constexpr float ratioY = 1.0f; // (float) resource.height / Config::get().resY;

        RenderResource(resource, layer, x, y, ratioX * resource.width, ratioY * resource.height, scale);
    }

    void UIRenderer::RenderResourceSlicedH(UIResource const &resource, GLint const layer, GLfloat const x, GLfloat const y,
                                           GLfloat const width, GLfloat const height, GLfloat const scale,
                                           GLfloat const sliceLeftPx, GLfloat const sliceRightPx) const {
        float const texW = static_cast<float>(resource.width);
        float const texH = static_cast<float>(resource.height);
        if (texW <= 2.f || texH <= 0.f || width <= 0.f || height <= 0.f) {
            RenderResource(resource, layer, x, y, width, height, scale);
            return;
        }
        float const aspectKeep = height / texH;
        float const leftSrc = std::clamp(sliceLeftPx, 0.f, texW - 2.f);
        float const rightSrc = std::clamp(sliceRightPx, 0.f, texW - leftSrc - 2.f);
        float const leftW = leftSrc * aspectKeep;
        float const rightW = rightSrc * aspectKeep;
        if (width <= leftW + rightW + 0.5f) {
            RenderResource(resource, layer, x, y, width, height, scale);
            return;
        }
        float const midW = width - leftW - rightW;
        float const uL = leftSrc / texW;
        float const uR = (texW - rightSrc) / texW;
        // 1. 左侧 1:1 锁定区（零拉伸）
        if (leftW > 0.01f) {
            RenderResource(resource, layer, x, y, leftW, height, scale, {0.f, 0.f, uL, 1.f});
        }
        // 2. 中间纯水平直段延展区（无弧线/斜边变形，轻微内缩 0.5 纹素杜绝线性过滤渗边）
        float const midU0 = std::min(uL + 0.5f / texW, uR);
        float const midU1 = std::max(uR - 0.5f / texW, midU0);
        if (midW > 0.01f) {
            RenderResource(resource, layer, x + leftW * scale, y, midW, height, scale, {midU0, 0.f, midU1, 1.f});
        }
        // 3. 右侧 1:1 封口区（零拉伸）
        if (rightW > 0.01f) {
            RenderResource(resource, layer, x + (leftW + midW) * scale, y, rightW, height, scale, {uR, 0.f, 1.f, 1.f});
        }
    }

    void UIRenderer::RenderResource(UIResource const &resource, GLint const layer, GLfloat const x, GLfloat const y, GLfloat const width,
                                    GLfloat const height, GLfloat const scale, glm::vec4 const uv) const {
        CHECK_F(layer >= 0 && layer <= 200, "Layer: %d is outside of range 0-200", layer);

        GLfloat const xpos{x};
        GLfloat const ypos{y};
        // Iterate through all characters
        GLfloat const w{width * scale};
        GLfloat const h{height * scale};
        // Update VBO
        GLfloat const vertices[6][4]{{xpos, ypos + h, uv.x, uv.y}, {xpos, ypos, uv.x, uv.w}, {xpos + w, ypos, uv.z, uv.w},
                                     {xpos, ypos + h, uv.x, uv.y}, {xpos + w, ypos, uv.z, uv.w}, {xpos + w, ypos + h, uv.z, uv.y}};

        // Activate the corresponding render state
        m_uiShader.use();
        m_uiShader.loadLayer(layer);
        m_uiShader.loadColour(glm::vec3(1, 1, 1));
        m_uiShader.loadProjectionMatrix(m_projectionMatrix);
        // Render menu texture over quad
        m_uiShader.loadUITexture(resource.textureID);

        glBindVertexArray(m_menuQuadVAO);
        // Update content of VBO memory
        glBindBuffer(GL_ARRAY_BUFFER, m_menuQuadVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        // Render quad
        glDrawArrays(GL_TRIANGLES, 0, 6);
        // Reset state
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);

        m_uiShader.unbind();
    }
} // namespace OpenNFS
