#include "TrackRenderer.h"
#include <algorithm>

#include "../Physics/Car.h"
#include "../Scene/GlobalLight.h"

namespace OpenNFS {
    TrackRenderer::TrackRenderer() {
        InitLightQuadBuffers();
    }

    void TrackRenderer::InitLightQuadBuffers() {
        // Billboard quad vertices: position (vec3) + UV (vec2) interleaved
        constexpr float kLightSize = 1.0f;

        // 6 vertices for 2 triangles (indices: 0,1,2 and 0,2,3)
        GLfloat const quadVertices[] = {
            // Position                     // UV
            -kLightSize, -kLightSize, 0.0f, 1.0f, 1.0f, // bottom-left
            -kLightSize, kLightSize,  0.0f, 0.0f, 1.0f, // top-left
            kLightSize,  kLightSize,  0.0f, 0.0f, 0.0f, // top-right
            -kLightSize, -kLightSize, 0.0f, 1.0f, 1.0f, // bottom-left
            kLightSize,  kLightSize,  0.0f, 0.0f, 0.0f, // top-right
            kLightSize,  -kLightSize, 0.0f, 1.0f, 0.0f, // bottom-right
        };

        glGenVertexArrays(1, &m_lightQuadVAO);
        glGenBuffers(1, &m_lightQuadVBO);

        glBindVertexArray(m_lightQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_lightQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

        // Attribute 0: position (vec3)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), nullptr);

        // Attribute 1: UV (vec2)
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), reinterpret_cast<void *>(3 * sizeof(GLfloat)));

        // Reset state
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    void TrackRenderer::Render(std::vector<std::shared_ptr<CarAgent>> const &racers, BaseCamera const &camera,
                               GLuint const trackTextureArrayID, std::vector<std::shared_ptr<Entity>> const &visibleEntities,
                               std::vector<LibOpenNFS::BaseLight const *> const &lights, ParamData const &userParams,
                               GLuint const depthTextureID, float const ambientFactor, FogParameters const &fog,
                               std::vector<Track::StaticBatch> const *staticBatches, bool const isMirror) {
        m_trackShader.use();
        m_trackShader.loadFog(fog);
        // This shader state doesn't change during a track renderpass
        m_trackShader.setClassic(userParams.useClassicGraphics);
        m_trackShader.loadProjectionViewMatrices(camera.projectionMatrix, camera.viewMatrix);
        m_trackShader.loadCameraPosition(camera.position);
        m_trackShader.loadSpecular(userParams.trackSpecDamper, userParams.trackSpecReflectivity);
        m_trackShader.bindTextureArray(trackTextureArrayID);
        m_trackShader.loadAmbientFactor(ambientFactor);
        if (!userParams.useClassicGraphics) {
#ifdef __SWITCH__
            if (isMirror && lights.size() > 4) {
                std::vector<LibOpenNFS::BaseLight const *> mirrorLights(lights.begin(), lights.begin() + 4);
                m_trackShader.loadLights(mirrorLights);
            } else {
                m_trackShader.loadLights(lights);
            }
#else
            m_trackShader.loadLights(lights);
#endif
        }

        // Collect all active spotlights from all racers
        glm::vec3 const camForward{-camera.viewMatrix[0][2], -camera.viewMatrix[1][2], -camera.viewMatrix[2][2]};
        std::vector<Spotlight> activeSpotlights;
        activeSpotlights.reserve(racers.size() * 2);
        for (auto const &racer : racers) {
            if (racer->vehicle->vehicleState.headlightsActive) {
                glm::vec3 const toCar = racer->vehicle->carBodyModel.position - camera.position;
                float const distSq = glm::dot(toCar, toCar);
                // 超过 90m 或完全在相机背后 28m 以上的大灯对当前视口路面无可见贡献，直接跳过
                if (distSq > 8100.0f) continue;
                if (distSq > 784.0f && glm::dot(toCar, camForward) < -24.0f) continue;
                activeSpotlights.push_back(racer->vehicle->leftHeadLight);
                activeSpotlights.push_back(racer->vehicle->rightHeadLight);
            }
        }
        if (activeSpotlights.size() > 1) {
            std::stable_sort(activeSpotlights.begin(), activeSpotlights.end(), [&](auto const &a, auto const &b) {
                auto const da = a.position - camera.position, db = b.position - camera.position;
                return glm::dot(da, da) < glm::dot(db, db);
            });
        }
#ifdef __SWITCH__
        // Switch 端裁剪最近聚光灯数量（主视口 6 盏，后视镜 2 盏），确保夜雨全开大灯稳锁 60 FPS
        size_t const maxSpots = isMirror ? 2u : 6u;
        if (activeSpotlights.size() > maxSpots) {
            activeSpotlights.resize(maxSpots);
        }
#endif
        m_trackShader.loadSpotlights(activeSpotlights);

        // Global Light is always 0th index
        auto const globalLight{dynamic_cast<GlobalLight const *>(lights.at(0))};
        CHECK_F(globalLight->type == LibOpenNFS::LightType::GLOBAL_LIGHT, "Light 0 is not GLOBAL_LIGHT");

        // Load CSM data for shadows only when dynamic shadows are active
        bool const enableShadows = !userParams.useClassicGraphics && depthTextureID != 0;
        m_trackShader.setUseShadows(enableShadows);
        if (enableShadows) {
            m_trackShader.loadCascadeData(globalLight->cascadeData);
            m_trackShader.loadShadowMapTextureArray(depthTextureID);
        }

        m_trackShader.setAdditive(false);

        // 1. 高速绘制空间分块合批的静态赛道几何（严格视锥剔除，仅保护相机极近 85m 防边缘闪烁）
        glDisable(GL_BLEND);
        if (staticBatches && !staticBatches->empty()) {
            glm::mat4 const identity(1.0f);
            m_trackShader.loadTransformMatrix(identity);
            constexpr float kForceKeepDist = 85.0f;
            float const maxDist = isMirror ? 220.0f : 1100.0f;
            for (auto const &batch : *staticBatches) {
                if (!batch.vao || batch.vertexCount <= 0) continue;
                float const dist = glm::distance(camera.position, batch.center) - batch.radius;
                if (dist > maxDist) continue;
                if (dist > kForceKeepDist && !camera.viewFrustum.CheckIntersection(batch.bounds)) {
                    continue;
                }
                glBindVertexArray(batch.vao);
                glDrawArrays(GL_TRIANGLES, 0, batch.vertexCount);
            }
            glBindVertexArray(0);
        }

        // 2. 绘制动态、动画与未合批实体
        for (auto const &entity : visibleEntities) {
            if (entity->Batched() || entity->Blend() != LibOpenNFS::TrackBlend::Opaque)
                continue;
            m_trackShader.loadTransformMatrix(entity->Model().ModelMatrix);
            entity->Model().Render();
        }
        glEnable(GL_BLEND);
        m_trackShader.unbind();
        m_trackShader.HotReload();
    }

    void TrackRenderer::RenderAdditive(BaseCamera const &camera, GLuint texture,
                                       std::vector<std::shared_ptr<Entity>> const &visibleEntities, FogParameters const &fog) {
        bool hasAdditive = false;
        for (auto const &entity : visibleEntities) {
            if (entity->Blend() == LibOpenNFS::TrackBlend::Additive) {
                hasAdditive = true;
                break;
            }
        }
        if (!hasAdditive) return;

        m_trackShader.use();
        m_trackShader.loadProjectionViewMatrices(camera.projectionMatrix, camera.viewMatrix);
        m_trackShader.bindTextureArray(texture);
        m_trackShader.loadFog(fog);
        glEnable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ZERO, GL_ONE);
        m_trackShader.setAdditive(true);
        for (auto const &entity : visibleEntities) {
            if (entity->Blend() != LibOpenNFS::TrackBlend::Additive)
                continue;
            m_trackShader.loadTransformMatrix(entity->Model().ModelMatrix);
            entity->Model().Render();
        }
        m_trackShader.setAdditive(false);
        glDepthMask(GL_TRUE);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        m_trackShader.unbind();
    }

    void TrackRenderer::RenderLights(BaseCamera const &camera, std::vector<BaseLight const *> const &lights, bool const isMirror) {
        bool hasTrackLight = false;
        for (auto const &light : lights) {
            if (light->type == TRACK_LIGHT && glm::dot(glm::vec3(light->colour), glm::vec3(light->colour)) > 0.0004f) {
                hasTrackLight = true;
                break;
            }
        }
        if (!hasTrackLight) return;

        glEnable(GL_BLEND);
        // 路灯光晕使用加法混合，避免光晕外缘在白天变成黑色遮挡方块
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);

        m_billboardShader.use();
        m_billboardShader.loadMatrices(camera.projectionMatrix, camera.viewMatrix);

        glBindVertexArray(m_lightQuadVAO);

        glm::vec3 const camForward{-camera.viewMatrix[0][2], -camera.viewMatrix[1][2], -camera.viewMatrix[2][2]};
        float const maxDistSq = isMirror ? (130.0f * 130.0f) : (260.0f * 260.0f);
        int drawn = 0;
        int const maxDrawn = isMirror ? 24 : 72;
        for (auto const &light : lights) {
            if (drawn >= maxDrawn) break;
            if (light->type == TRACK_LIGHT && glm::dot(glm::vec3(light->colour), glm::vec3(light->colour)) > 0.0004f) {
                glm::vec3 const toLight = light->position - camera.position;
                float const distSq = glm::dot(toLight, toLight);
                if (distSq > maxDistSq) continue;
                if (glm::dot(toLight, camForward) < -4.0f) continue;
                auto const trackLight = static_cast<TrackLight const *>(light);
                m_billboardShader.loadLight(trackLight);
                glDrawArrays(GL_TRIANGLES, 0, 6);
                ++drawn;
            }
        }

        glBindVertexArray(0);
        m_billboardShader.unbind();
        m_billboardShader.HotReload();

        glDepthMask(GL_TRUE);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }

    TrackRenderer::~TrackRenderer() {
        // Cleanup VAO/VBO
        if (m_lightQuadVAO != 0) {
            glDeleteVertexArrays(1, &m_lightQuadVAO);
        }
        if (m_lightQuadVBO != 0) {
            glDeleteBuffers(1, &m_lightQuadVBO);
        }

        // Cleanup shaders
        m_trackShader.cleanup();
        m_billboardShader.cleanup();
    }
} // namespace OpenNFS
