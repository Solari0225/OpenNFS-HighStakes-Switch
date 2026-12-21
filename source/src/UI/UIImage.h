#pragma once

#include "UIElement.h"
#include "UIResource.h"

namespace OpenNFS {
    class UIImage final : public UIElement {
      public:
        UIImage(UIResource const &_resource, float _scale, uint32_t _layer, glm::vec2 const &_location, std::string id = "");
        void Update(glm::vec2 const &cursorPosition, bool click) override;

        UIResource resource;
        bool cover{false};
        bool contain{false};
        glm::vec2 size{0.0f};
        float sliceLeft{0.0f};
        float sliceRight{0.0f};
        glm::vec4 srcUv{0.0f, 0.0f, 1.0f, 1.0f};
    };
} // namespace OpenNFS
