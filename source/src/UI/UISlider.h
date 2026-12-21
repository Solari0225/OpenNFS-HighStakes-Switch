#pragma once
#include "UIElement.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace OpenNFS {
    // Normalized slider. Pointer capture is owned by UIManager, just like dropdowns.
    class UISlider final : public UIElement {
      public:
        UISlider(float scale, uint32_t layer, glm::vec2 location, std::string id)
            : UIElement(UIElementType::Slider, scale, layer, location, std::move(id)) {}

        bool Contains(glm::vec2 point) const {
            return visible && enabled && point.x >= location.x && point.x <= location.x + size.x * scale &&
                   point.y >= location.y && point.y <= location.y + size.y * scale;
        }
        void SetValue(float next, bool notify = false) {
            next = std::isfinite(next) ? std::clamp(next, 0.f, 1.f) : 0.f;
            if (value == next) return;
            value = next;
            if (notify) Activate();
        }
        void Update(glm::vec2 const &cursor, bool click) override {
            if (!visible || !enabled) { dragging = hovered = false; return; }
            hovered = Contains(cursor);
            if (click && hovered) dragging = true;
            if (dragging) {
                // 与三段切片 BkNo (459x22: 左胶囊+左箭头 176px, 右箭头 27px) 精确同步的滑轨命中区
                float const aspectKeep = size.y / 22.f;
                float const leftCap = 176.f * aspectKeep;
                float const rightCap = 27.f * aspectKeep;
                float const trackStart = (size.x > leftCap + rightCap + 24.f) ? (leftCap + 2.f) : (size.x * 0.35f);
                float const trackSpan = (size.x > leftCap + rightCap + 24.f) ? (size.x - leftCap - rightCap - 4.f) : (size.x * 0.60f);
                float const x0 = location.x + trackStart * scale;
                float const trackW = std::max(1.f, trackSpan * scale);
                SetValue((cursor.x - x0) / trackW, true);
            }
        }
        glm::vec2 size{200, 40};
        float value{}, textScale{1.f};
        bool focused{}, hovered{}, dragging{};
        std::string text, fontName{"default"};
        glm::vec4 colour{1.f}, accent{0.45f, 0.6f, 0.9f, 1.f}, hoverColour{1.f};
    };
}
