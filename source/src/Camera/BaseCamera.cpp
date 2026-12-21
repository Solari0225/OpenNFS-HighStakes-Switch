#include "BaseCamera.h"

#include "../Config.h"
#include <algorithm>
#include <cmath>

namespace OpenNFS {
    namespace {
        float CurrentAspectRatio() {
            uint32_t const w = Config::get().windowSizeX ? Config::get().windowSizeX : Config::get().resX;
            uint32_t const h = Config::get().windowSizeY ? Config::get().windowSizeY : Config::get().resY;
            if (w > 0 && h > 0) return static_cast<float>(w) / static_cast<float>(h);
            return 16.0f / 9.0f;
        }
    } // namespace

    BaseCamera::BaseCamera(CameraMode const mode, InputManager const &inputManager) : m_inputManager(inputManager) {
        m_fov = std::clamp(Config::get().display.cameraFov, 55.f, 90.f);
        m_aspect = CurrentAspectRatio();
        // Initial position : on +Z
        position = glm::vec3(0, 0, 0);
        // 使用真实宽屏宽高比与合理近裁剪面，消除 4:3 横向拉伸和远距深度精度失真
        projectionMatrix = glm::perspective(glm::radians(m_fov), m_aspect, 0.2f, 2500.0f);
        m_mode = mode;
    }

    void BaseCamera::ResetView() {
        position = glm::vec3(0, 0, 0);
        m_horizontalAngle = 3.14f;
        m_verticalAngle = 0.0f;
        m_direction =
            glm::vec3(cos(m_verticalAngle) * sin(m_horizontalAngle), sin(m_verticalAngle), cos(m_verticalAngle) * cos(m_horizontalAngle));
        glm::vec3 const right{sin(m_horizontalAngle - 3.14f / 2.0f), 0, cos(m_horizontalAngle - 3.14f / 2.0f)};
        // Reset view matrix
        viewMatrix = glm::lookAt(position, position + m_direction, glm::cross(right, m_direction));
    }

    void BaseCamera::UpdateFrustum() {
        float const targetFov = std::clamp(Config::get().display.cameraFov, 55.f, 90.f);
        float const targetAspect = CurrentAspectRatio();
        if (std::abs(targetFov - m_fov) > 0.05f || std::abs(targetAspect - m_aspect) > 0.005f) {
            m_fov = targetFov;
            m_aspect = targetAspect;
            projectionMatrix = glm::perspective(glm::radians(m_fov), m_aspect, 0.2f, 2500.0f);
        }
        viewFrustum.Update(projectionMatrix * viewMatrix);
    }
} // namespace OpenNFS
