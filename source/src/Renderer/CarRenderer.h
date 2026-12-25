#pragma once

#include <span>
#include "../Camera/BaseCamera.h"
#include "../Physics/Car.h"
#include "../Scene/GlobalLight.h"
#include "Shaders/CarShader.h"
#include "VehicleLampRenderer.h"

namespace OpenNFS {
    class CarRenderer {
      public:
        explicit CarRenderer() = default;
        ~CarRenderer();
        void SetEnvironmentMap(LibOpenNFS::Shared::SkyImage const &image) { m_carShader.SetEnvironmentMap(image); }
        void Render(std::shared_ptr<Car> const &car, BaseCamera const &camera, std::vector<BaseLight const *> const &trackLights,
                    GLuint shadowMapArrayID, bool showroom = false, FogParameters const &fog = {});
        // 赛场多车按 Shader 分阶段批处理：1 次 m_shadowProg + 1 次 m_carShader（仅上传 1 次 fogTable/lights/矩阵）+ 车灯 Pass
        void RenderBatch(std::span<std::shared_ptr<Car> const> cars, BaseCamera const &camera,
                         std::vector<BaseLight const *> const &trackLights, GLuint shadowMapArrayID,
                         FogParameters const &fog = {}, bool isMirror = false);

      private:
        void RenderCarBodyMeshes(std::shared_ptr<Car> const &car) const;
        void RenderCarLamps(std::shared_ptr<Car> const &car, BaseCamera const &camera, FogParameters const &fog, float carDistSq);
        // Create and compile our GLSL programs from the shaders
        CarShader m_carShader;
        VehicleLampRenderer m_lamps;
        std::shared_ptr<LibOpenNFS::Car::MetaData::Cockpit const> m_cockpit;
        GLuint m_cockpitTexture{};
        std::vector<GLCarModel> m_cockpitModels;
        void PrepareCockpit(std::shared_ptr<LibOpenNFS::Car::MetaData::Cockpit const> const &cockpit);
        // 超轻量程序化坡道贴地车底柔和阴影（零 FBO / 零纹理带宽）
        void EnsureUnderShadow();
        void RenderUnderShadow(std::shared_ptr<Car> const &car, BaseCamera const &camera, FogParameters const &fog);
        GLuint m_shadowProg{};
        GLuint m_shadowVao{};
        GLuint m_shadowVbo{};
        GLint m_shadowMvpLoc{-1};
        GLint m_shadowAlphaLoc{-1};
    };
} // namespace OpenNFS
