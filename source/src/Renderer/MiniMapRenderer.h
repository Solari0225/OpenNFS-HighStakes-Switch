#pragma once

#include <GL/glew.h>
#include <algorithm>
#include <glm/glm.hpp>
#include <vector>

#include "../Scene/Track.h"
#include "Shaders/MiniMapShader.h"

namespace OpenNFS {
    class CarAgent;
    class MiniMapRenderer {
      public:
        explicit MiniMapRenderer() = default;
        ~MiniMapRenderer();
        void CycleMode() {
            m_mode = (m_mode + 1) % 4;
        }
        void Zoom(int direction) {
            m_zoom = std::clamp(m_zoom + direction, 1, 4);
        }
        // 原版模式 0=局部跟随, 1=完整全图(默认 1:1 对齐原版), 2=居中透明大图, 3=关闭
        bool IsCornerVisible() const { return m_mode == 0 || m_mode == 1; }
        void Render(std::shared_ptr<Track> const &track, std::vector<std::shared_ptr<CarAgent>> const &racers, int windowWidth,
                    int windowHeight, GLuint ballTex = 0, bool origTopLeftHud = true);

      private:
        void _Rescale();
        void DrawClassic(Track const &track, std::vector<std::shared_ptr<CarAgent>> const &racers,
                         GLuint ballTex, bool origTopLeftHud);
        unsigned m_mode{1}; // 默认原版全图轮廓，按 MINUS 循环切换 局部/全图/居中大图/关闭
        int m_zoom{1};
        Track const *m_cachedTrack{};
        std::vector<glm::vec2> m_outline;
        glm::vec2 m_mapMinimum{}, m_mapMaximum{};

        static constexpr float kVehicleScale{40.f};
        static constexpr float kMinimapFraction{0.25f};
        static constexpr int kMinimapPadding{100};

        glm::mat4 projectionMatrix{};
        MiniMapShader m_miniMapShader;
        float left{0.f};
        float right{0.f};
        float bottom{0.f};
        float top{0.f};
    };
} // namespace OpenNFS
