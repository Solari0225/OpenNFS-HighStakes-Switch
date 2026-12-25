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
        // Collect all active spotlights from all racers once per pass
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
        // Switch 端主视口保留最近 4 盏大灯，后视镜小窗跳过逐像素聚光循环削平每 4 帧尖峰
        size_t const maxSpots = isMirror ? 0u : 4u;
        if (activeSpotlights.size() > maxSpots) {
            activeSpotlights.resize(maxSpots);
        }
#endif

        // Global Light is always 0th index
        auto const globalLight{dynamic_cast<GlobalLight const *>(lights.at(0))};
        CHECK_F(globalLight->type == LibOpenNFS::LightType::GLOBAL_LIGHT, "Light 0 is not GLOBAL_LIGHT");

        bool const enableShadows = !userParams.useClassicGraphics && depthTextureID != 0;

        // 视锥剔除静态赛道批次，拆分纯不透明批次（Early-Z 近→远排序）与镂空批次
        struct OrderedBatch {
            Track::StaticBatch const *batch;
            float dist;
        };
        std::vector<OrderedBatch> opaqueBatches;
        std::vector<Track::StaticBatch const *> cutoutBatches;
        if (staticBatches && !staticBatches->empty()) {
            opaqueBatches.reserve(staticBatches->size());
            cutoutBatches.reserve(staticBatches->size() / 2 + 1);
#ifdef __SWITCH__
            constexpr float kForceKeepDist = 60.0f;
            float const maxDist = isMirror ? 115.0f : 580.0f;
            float const maxCutoutDist = isMirror ? 72.0f : 360.0f;
#else
            constexpr float kForceKeepDist = 85.0f;
            float const maxDist = isMirror ? 220.0f : 1100.0f;
            float const maxCutoutDist = maxDist;
#endif
            for (auto const &batch : *staticBatches) {
                if (!batch.vao || batch.vertexCount <= 0) continue;
                float const dist = glm::distance(camera.position, batch.center) - batch.radius;
                if (dist > (batch.hasCutout ? maxCutoutDist : maxDist)) continue;
                if (dist > kForceKeepDist && !camera.viewFrustum.CheckIntersection(batch.bounds)) {
                    continue;
                }
                if (batch.hasCutout) {
                    cutoutBatches.push_back(&batch);
                } else {
                    opaqueBatches.push_back({&batch, dist});
                }
            }
            if (opaqueBatches.size() > 1) {
                std::sort(opaqueBatches.begin(), opaqueBatches.end(),
                          [](OrderedBatch const &a, OrderedBatch const &b) { return a.dist < b.dist; });
            }
        }

        bool hasDynamicOpaque = false;
        for (auto const &entity : visibleEntities) {
            if (!entity->Batched() && entity->Blend() == LibOpenNFS::TrackBlend::Opaque) {
                hasDynamicOpaque = true;
                break;
            }
        }

        auto setupShader = [&](TrackShader const &shader) {
            shader.use();
            shader.loadFog(fog);
            shader.setClassic(userParams.useClassicGraphics);
            shader.loadProjectionViewMatrices(camera.projectionMatrix, camera.viewMatrix);
            shader.loadCameraPosition(camera.position);
            shader.loadSpecular(userParams.trackSpecDamper, userParams.trackSpecReflectivity);
            shader.bindTextureArray(trackTextureArrayID);
            shader.loadAmbientFactor(ambientFactor);
            if (!userParams.useClassicGraphics) {
#ifdef __SWITCH__
                if (isMirror && !lights.empty()) {
                    std::vector<LibOpenNFS::BaseLight const *> mirrorLights{lights.front()};
                    shader.loadLights(mirrorLights);
                } else {
                    shader.loadLights(lights);
                }
#else
                shader.loadLights(lights);
#endif
            }
            shader.loadSpotlights(activeSpotlights);
            shader.setUseShadows(enableShadows);
            if (enableShadows) {
                shader.loadCascadeData(globalLight->cascadeData);
                shader.loadShadowMapTextureArray(depthTextureID);
            }
            shader.setAdditive(false);
        };

        glDisable(GL_BLEND);
        glm::mat4 const identity(1.0f);

        // 1. 纯不透明静态赛道批次：无 discard 着色器 + 近→远排序，100% 触发 Tegra X1 硬件 Early-Z / Hi-Z
        if (!opaqueBatches.empty()) {
            setupShader(m_trackOpaqueShader);
            m_trackOpaqueShader.loadTransformMatrix(identity);
            for (auto const &entry : opaqueBatches) {
                glBindVertexArray(entry.batch->vao);
                glDrawArrays(GL_TRIANGLES, 0, entry.batch->vertexCount);
            }
            glBindVertexArray(0);
            m_trackOpaqueShader.unbind();
        }

        // 2. 含透明镂空贴图的静态批次（树叶/围栏/指示牌）及未合批动态实体
        if (!cutoutBatches.empty() || hasDynamicOpaque) {
            setupShader(m_trackShader);
            if (!cutoutBatches.empty()) {
                m_trackShader.loadTransformMatrix(identity);
                for (auto const *batch : cutoutBatches) {
                    glBindVertexArray(batch->vao);
                    glDrawArrays(GL_TRIANGLES, 0, batch->vertexCount);
                }
                glBindVertexArray(0);
            }
            if (hasDynamicOpaque) {
                for (auto const &entity : visibleEntities) {
                    if (entity->Batched() || entity->Blend() != LibOpenNFS::TrackBlend::Opaque)
                        continue;
                    m_trackShader.loadTransformMatrix(entity->Model().ModelMatrix);
                    entity->Model().Render();
                }
            }
            m_trackShader.unbind();
        }

        glEnable(GL_BLEND);
        m_trackOpaqueShader.HotReload();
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
        m_trackOpaqueShader.cleanup();
        m_trackShader.cleanup();
        m_billboardShader.cleanup();
    }
} // namespace OpenNFS
