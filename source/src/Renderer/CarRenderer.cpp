#include "CarRenderer.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/type_ptr.hpp>

namespace OpenNFS {
    void CarRenderer::Render(std::shared_ptr<Car> const &car, BaseCamera const &camera, std::vector<BaseLight const *> const &trackLights,
                             GLuint const shadowMapArrayID, bool const showroom, FogParameters const &fog) {
        bool const interior = camera.interiorVehicle == car.get();
        if (interior) {
            PrepareCockpit(car->assetData.metadata.cockpit);
            if (!m_cockpit) return;
            if (m_cockpitModels.empty()) {
                auto const size = ImGui::GetIO().DisplaySize;
                ImGui::GetBackgroundDrawList()->AddImage(m_cockpitTexture, {0, 0}, size);
                return;
            }
        }
        float carDistSq = 0.0f;
        if (!showroom && !interior) {
            // 相机后方与超远方车辆高速剔除（兼容镜像模式，永不误剔玩家座驾与近车）
            glm::vec3 const toCar = car->carBodyModel.position - camera.position;
            carDistSq = glm::dot(toCar, toCar);
#ifdef __SWITCH__
            constexpr float kMaxCarDistSq = 240.0f * 240.0f;
            constexpr float kMaxShadowDistSq = 85.0f * 85.0f;
#else
            constexpr float kMaxCarDistSq = 360.0f * 360.0f;
            constexpr float kMaxShadowDistSq = 165.0f * 165.0f;
#endif
            if (carDistSq > kMaxCarDistSq) return;
            if (carDistSq > 14.0f * 14.0f) {
                glm::vec3 const camForward{-camera.viewMatrix[0][2], -camera.viewMatrix[1][2], -camera.viewMatrix[2][2]};
                if (glm::dot(toCar, camForward) < -6.5f) return;
            }
            if (carDistSq <= kMaxShadowDistSq) {
                RenderUnderShadow(car, camera, fog);
            }
        }
        m_carShader.use();
        m_carShader.loadFog(showroom ? FogParameters{} : fog);
        m_carShader.setShowroom(showroom);
        m_carShader.loadDepthBias(0.f);

        // This shader state doesn't change during a car renderpass
        m_carShader.loadProjectionViewMatrices(camera.projectionMatrix, camera.viewMatrix);
        m_carShader.loadCameraPosition(camera.position);
        m_carShader.setPolyFlagged(car->carBodyModel.m_polygon_flags.empty());
        m_carShader.loadCarColour(glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
        m_carShader.loadPaintPalette(interior ? glm::vec4(-1.f) : car->assetData.metadata.paintAlphaCodes,
                                    car->vehicleState.colourInterior, car->vehicleState.colourDriver);
        if (!interior && car->assetData.metadata.paintAlphaCodes.x >= 0)
            m_carShader.loadCarColour(car->vehicleState.colour, car->vehicleState.colourSecondary);
        m_carShader.loadLights(trackLights);
        m_carShader.loadEnvironmentMapTexture();

        // Load CSM data for shadows
        bool const enableShadows = !showroom && shadowMapArrayID != 0;
        m_carShader.setUseShadows(enableShadows);
        if (enableShadows) {
            m_carShader.loadCascadeData(dynamic_cast<GlobalLight const *>(trackLights.front())->cascadeData);
            m_carShader.loadShadowMapTextureArray(shadowMapArrayID);
        }

        // Check if we're texturing the car from multiple textures, if we are, let the shader know with a uniform and bind texture array
        m_carShader.setMultiTextured(car->renderInfo.isMultitexturedModel);
        if (car->renderInfo.isMultitexturedModel) {
            m_carShader.bindTextureArray(car->renderInfo.textureArrayID);
        } else {
            m_carShader.loadCarTexture(car->renderInfo.textureID);
        }

        if (interior) {
            m_carShader.setMultiTextured(false);
            m_carShader.setPolyFlagged(false);
            m_carShader.loadCarTexture(m_cockpitTexture);
            m_carShader.loadSpecular(1.f, 0.f, 0.f);
            for (std::size_t index = 0; index < m_cockpitModels.size(); ++index) {
                using Lighting = LibOpenNFS::Car::MetaData::Cockpit::Lighting;
                auto const lighting = index < m_cockpit->meshLighting.size() ? m_cockpit->meshLighting[index] : Lighting::Always;
                if ((lighting == Lighting::LightsOn && !car->vehicleState.headlightsActive) ||
                    (lighting == Lighting::LightsOff && car->vehicleState.headlightsActive)) continue;
                auto &model = m_cockpitModels[index];
                auto const transform = glm::translate(glm::mat4(1), car->carBodyModel.position) *
                    glm::mat4_cast(car->carBodyModel.orientation) * glm::translate(glm::mat4(1), model.initialPosition);
                m_carShader.loadTransformationMatrix(transform);
                model.Render();
            }
            m_carShader.unbind();
            return;
        }

        // Render the Car models
        RenderCarBodyMeshes(car);

        m_carShader.unbind();
        if (!showroom) {
            RenderCarLamps(car, camera, fog, carDistSq);
        }
    }

    void CarRenderer::RenderCarBodyMeshes(std::shared_ptr<Car> const &car) const {
        for (auto &misc_model : car->miscModels) {
            m_carShader.loadTransformationMatrix(misc_model.ModelMatrix);
            m_carShader.loadSpecular(misc_model.specularDamper, 0, 0);
            misc_model.Render();
        }

        m_carShader.loadDepthBias(car->assetData.metadata.wheelDepthBiasMetres);
        m_carShader.loadTransformationMatrix(car->leftFrontWheelModel.ModelMatrix);
        m_carShader.loadSpecular(car->leftFrontWheelModel.specularDamper, 0, 0);
        car->leftFrontWheelModel.Render();

        m_carShader.loadTransformationMatrix(car->leftRearWheelModel.ModelMatrix);
        m_carShader.loadSpecular(car->leftRearWheelModel.specularDamper, 0, 0);
        car->leftRearWheelModel.Render();

        m_carShader.loadTransformationMatrix(car->rightFrontWheelModel.ModelMatrix);
        m_carShader.loadSpecular(car->rightFrontWheelModel.specularDamper, 0, 0);
        car->rightFrontWheelModel.Render();

        m_carShader.loadTransformationMatrix(car->rightRearWheelModel.ModelMatrix);
        m_carShader.loadSpecular(car->rightRearWheelModel.specularDamper, 0, 0);
        car->rightRearWheelModel.Render();

        m_carShader.loadDepthBias(0.f);
        m_carShader.loadTransformationMatrix(car->carBodyModel.ModelMatrix);
        m_carShader.loadSpecular(car->carBodyModel.specularDamper, car->carBodyModel.specularReflectivity,
                                 car->carBodyModel.envReflectivity);
        m_carShader.loadCarColour(car->vehicleState.colour,
                                  car->vehicleState.colourSecondary);
        car->carBodyModel.Render();
    }

    void CarRenderer::RenderCarLamps(std::shared_ptr<Car> const &car, BaseCamera const &camera, FogParameters const &fog, float const carDistSq) {
#ifdef __SWITCH__
        bool const drawRegularLamps = (carDistSq <= 95.0f * 95.0f);
        bool const drawSirenLamps = (carDistSq <= 165.0f * 165.0f);
#else
        bool const drawRegularLamps = true;
        bool const drawSirenLamps = true;
#endif
        if (!drawRegularLamps && !drawSirenLamps) return;
        glm::vec3 const forward = glm::normalize(car->leftHeadLight.direction);
        auto drawLamp = [&](glm::vec3 position, glm::vec3 direction, glm::vec3 colour, float radius) {
            glm::vec3 const toCamera = camera.position - position;
            float const distance = glm::length(toCamera);
            if (distance <= .001f) return;
            float const facing = glm::clamp(glm::dot(toCamera / distance, direction) * 2.f, 0.f, 1.f);
            if (facing <= 0) return;
            m_lamps.Draw(camera.projectionMatrix, camera.viewMatrix, position + direction * .025f,
                         colour * facing, radius, fog);
        };
        if (drawRegularLamps) {
            bool leftHeadBroken = false, rightHeadBroken = false;
            bool leftTailBroken = false, rightTailBroken = false;
            if (auto const *sim = car->GetNFS4Simulation()) {
                leftHeadBroken = sim->state.damage.frontLeftLampBroken;
                rightHeadBroken = sim->state.damage.frontRightLampBroken;
                leftTailBroken = sim->state.damage.rearLeftLampBroken;
                rightTailBroken = sim->state.damage.rearRightLampBroken;
            }
            if (car->vehicleState.headlightsActive) {
                if (!leftHeadBroken) drawLamp(car->leftHeadLight.position, forward, {1, .95f, .85f}, .18f);
                if (!rightHeadBroken) drawLamp(car->rightHeadLight.position, forward, {1, .95f, .85f}, .18f);
            }
            if (car->leftTailLight.active && !leftTailBroken) {
                drawLamp(car->leftTailLight.position, -forward, glm::vec3(car->leftTailLight.colour), .14f);
            }
            if (car->rightTailLight.active && !rightTailBroken) {
                drawLamp(car->rightTailLight.position, -forward, glm::vec3(car->rightTailLight.colour), .14f);
            }
        }
        // 警车车顶红蓝交替爆闪警灯（全方位可见，优先采用 FCE 原版 Siren Dummy 点位）
        if (drawSirenLamps && car->vehicleState.sirenActive) {
            float const phase = car->vehicleState.sirenPhase;
            bool const flashA = (std::fmod(phase, 0.25f) < 0.125f);
            glm::vec3 const redCol{1.0f, 0.10f, 0.10f};
            glm::vec3 const blueCol{0.12f, 0.42f, 1.0f};
            glm::vec3 const origin = car->carBodyModel.position - car->carBodyModel.orientation * car->carBodyModel.initialPosition;
            glm::quat const rot = car->carBodyModel.orientation;
            int drawnSirens = 0;
            for (auto const &dummy : car->assetData.metadata.dummies) {
                if (dummy.name.empty() || (dummy.name[0] != 'S' && dummy.name[0] != 's')) continue;
                bool const isBlue = dummy.name.size() > 1 && (dummy.name[1] == 'B' || dummy.name[1] == 'b');
                bool const isEven = dummy.name.size() > 3 && (dummy.name[3] == 'E' || dummy.name[3] == 'e');
                bool const lit = isEven ? !flashA : flashA;
                if (lit) {
                    glm::vec3 const wp = origin + rot * dummy.position;
                    m_lamps.Draw(camera.projectionMatrix, camera.viewMatrix, wp, isBlue ? blueCol : redCol, 0.34f, fog);
                }
                ++drawnSirens;
            }
            if (drawnSirens == 0) {
                glm::vec3 const roofBase = origin + rot * glm::vec3(0.f, 0.72f, 0.08f);
                glm::vec3 const sideOff = rot * glm::vec3(0.36f, 0.f, 0.f);
                if (flashA) {
                    m_lamps.Draw(camera.projectionMatrix, camera.viewMatrix, roofBase + sideOff, redCol, 0.36f, fog);
                } else {
                    m_lamps.Draw(camera.projectionMatrix, camera.viewMatrix, roofBase - sideOff, blueCol, 0.36f, fog);
                }
            }
        }
    }

    void CarRenderer::RenderBatch(std::span<std::shared_ptr<Car> const> cars, BaseCamera const &camera,
                                  std::vector<BaseLight const *> const &trackLights, GLuint const shadowMapArrayID,
                                  FogParameters const &fog, bool const isMirror) {
        if (cars.empty()) return;
        struct VisibleCar {
            std::shared_ptr<Car> car;
            float distSq;
        };
        std::vector<VisibleCar> visible;
        visible.reserve(cars.size());
        glm::vec3 const camForward{-camera.viewMatrix[0][2], -camera.viewMatrix[1][2], -camera.viewMatrix[2][2]};
#ifdef __SWITCH__
        float const maxCarDistSq = isMirror ? (110.0f * 110.0f) : (240.0f * 240.0f);
        constexpr float kMaxShadowDistSq = 85.0f * 85.0f;
#else
        float const maxCarDistSq = isMirror ? (180.0f * 180.0f) : (360.0f * 360.0f);
        constexpr float kMaxShadowDistSq = 165.0f * 165.0f;
#endif
        for (auto const &car : cars) {
            if (!car) continue;
            if (!isMirror && camera.interiorVehicle == car.get()) {
                // 车内驾驶舱视角走独立内部渲染路径
                Render(car, camera, trackLights, shadowMapArrayID, false, fog);
                continue;
            }
            glm::vec3 const toCar = car->carBodyModel.position - camera.position;
            float const distSq = glm::dot(toCar, toCar);
            if (distSq > maxCarDistSq) continue;
            if (distSq > 14.0f * 14.0f && glm::dot(toCar, camForward) < -6.5f) continue;
            visible.push_back({car, distSq});
        }
        if (visible.empty()) return;

        // 按距离从近到远排序：近车先写深度，硬件 Early-Z 自动剔除被遮挡的后方车辆 Overdraw
        if (visible.size() > 1) {
            std::sort(visible.begin(), visible.end(),
                      [](VisibleCar const &a, VisibleCar const &b) { return a.distSq < b.distSq; });
        }

        // Pass 1：集中绘制车底接地投影（Switch 后视镜小窗跳过以进一步降耗）
#ifdef __SWITCH__
        if (!isMirror)
#endif
        {
            for (auto const &item : visible) {
                if (item.distSq <= kMaxShadowDistSq) {
                    RenderUnderShadow(item.car, camera, fog);
                }
            }
        }

        // Pass 2：单次绑定 CarShader 并一次性上传全帧共享 Uniform（消除 N 次 fogTable[64]/lights/矩阵重复上传）
        m_carShader.use();
        m_carShader.loadFog(fog);
        m_carShader.setShowroom(false);
        m_carShader.loadDepthBias(0.f);
        m_carShader.loadProjectionViewMatrices(camera.projectionMatrix, camera.viewMatrix);
        m_carShader.loadCameraPosition(camera.position);
#ifdef __SWITCH__
        if (isMirror && !trackLights.empty()) {
            std::vector<BaseLight const *> singleLight{trackLights.front()};
            m_carShader.loadLights(singleLight);
        } else {
            m_carShader.loadLights(trackLights);
        }
#else
        m_carShader.loadLights(trackLights);
#endif
        m_carShader.loadEnvironmentMapTexture();
        bool const enableShadows = !isMirror && shadowMapArrayID != 0;
        m_carShader.setUseShadows(enableShadows);
        if (enableShadows) {
            m_carShader.loadCascadeData(dynamic_cast<GlobalLight const *>(trackLights.front())->cascadeData);
            m_carShader.loadShadowMapTextureArray(shadowMapArrayID);
        }

        for (auto const &item : visible) {
            auto const &car = item.car;
            m_carShader.setPolyFlagged(car->carBodyModel.m_polygon_flags.empty());
            m_carShader.loadCarColour(glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
            m_carShader.loadPaintPalette(car->assetData.metadata.paintAlphaCodes,
                                         car->vehicleState.colourInterior, car->vehicleState.colourDriver);
            if (car->assetData.metadata.paintAlphaCodes.x >= 0) {
                m_carShader.loadCarColour(car->vehicleState.colour, car->vehicleState.colourSecondary);
            }
            m_carShader.setMultiTextured(car->renderInfo.isMultitexturedModel);
            if (car->renderInfo.isMultitexturedModel) {
                m_carShader.bindTextureArray(car->renderInfo.textureArrayID);
            } else {
                m_carShader.loadCarTexture(car->renderInfo.textureID);
            }
            RenderCarBodyMeshes(car);
        }
        m_carShader.unbind();

        // Pass 3：集中绘制车灯与警车爆闪灯 Billboard（Switch 后视镜跳过普通小灯，但保留追击警车红蓝爆闪灯）
#ifdef __SWITCH__
        for (auto const &item : visible) {
            if (!isMirror || item.car->vehicleState.sirenActive) {
                RenderCarLamps(item.car, camera, fog, item.distSq);
            }
        }
#else
        for (auto const &item : visible) {
            RenderCarLamps(item.car, camera, fog, item.distSq);
        }
#endif
    }

    CarRenderer::~CarRenderer() {
        glDeleteTextures(1, &m_cockpitTexture);
        if (m_shadowProg) glDeleteProgram(m_shadowProg);
        if (m_shadowVao) glDeleteVertexArrays(1, &m_shadowVao);
        if (m_shadowVbo) glDeleteBuffers(1, &m_shadowVbo);
        // Cleanup VBOs and shaders
        m_carShader.cleanup();
    }

    void CarRenderer::EnsureUnderShadow() {
        if (m_shadowProg != 0) return;
        char const *vsSrc = R"(#version 330 core
layout(location = 0) in vec2 aPos;
out vec2 vLocal;
uniform mat4 uMvp;
void main() {
    vLocal = aPos;
    gl_Position = uMvp * vec4(aPos.x, 0.0, aPos.y, 1.0);
}
)";
        char const *fsSrc = R"(#version 330 core
in vec2 vLocal;
out vec4 fragColor;
uniform float uAlpha;
void main() {
    // 双层椭圆圆角车身接地阴影：内核浓暗底盘投影 + 外圈平滑环境遮蔽柔边
    vec2 p = abs(vLocal) * 2.0; // [0..1]
    vec2 q = max(p - vec2(0.32, 0.48), vec2(0.0)) / vec2(0.68, 0.52);
    float d = length(q);
    if (d >= 1.0) discard;
    float core = smoothstep(1.0, 0.25, d);
    float inner = smoothstep(0.72, 0.05, d);
    float alpha = (core * 0.62 + inner * 0.38) * uAlpha;
    fragColor = vec4(0.02, 0.025, 0.04, alpha);
}
)";
        auto compile = [](GLenum type, char const *src) -> GLuint {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            return s;
        };
        GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
        GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
        m_shadowProg = glCreateProgram();
        glAttachShader(m_shadowProg, vs);
        glAttachShader(m_shadowProg, fs);
        glLinkProgram(m_shadowProg);
        glDeleteShader(vs);
        glDeleteShader(fs);
        m_shadowMvpLoc = glGetUniformLocation(m_shadowProg, "uMvp");
        m_shadowAlphaLoc = glGetUniformLocation(m_shadowProg, "uAlpha");

        constexpr float quad[12] = {
            -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,  0.5f,
            -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f
        };
        glGenVertexArrays(1, &m_shadowVao);
        glGenBuffers(1, &m_shadowVbo);
        glBindVertexArray(m_shadowVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_shadowVbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void CarRenderer::RenderUnderShadow(std::shared_ptr<Car> const &car, BaseCamera const &camera, FogParameters const &fog) {
        // 跳过空中警用直升机（车轮未分离或标记为 hel）
        if (car->assetData.id == "hel" || car->assetData.id == "0000") return;
        glm::vec3 const lf = car->leftFrontWheelModel.position;
        glm::vec3 const rf = car->rightFrontWheelModel.position;
        glm::vec3 const lr = car->leftRearWheelModel.position;
        glm::vec3 const rr = car->rightRearWheelModel.position;
        glm::vec3 const frontMid = (lf + rf) * 0.5f;
        glm::vec3 const rearMid = (lr + rr) * 0.5f;
        float const wheelbase = glm::length(frontMid - rearMid);
        float const trackWidth = glm::length(rf - lf);
        if (wheelbase < 0.8f || trackWidth < 0.5f) return;

        // 远距自动剔除并柔和淡出，节省填充率
        glm::vec3 const centerXZ = (frontMid + rearMid) * 0.5f;
        float const camDist = glm::distance(camera.position, centerXZ);
#ifdef __SWITCH__
        constexpr float kShadowFadeStart = 60.f;
        constexpr float kShadowFadeEnd = 85.f;
#else
        constexpr float kShadowFadeStart = 115.f;
        constexpr float kShadowFadeEnd = 165.f;
#endif
        if (camDist > kShadowFadeEnd) return;

        EnsureUnderShadow();
        if (!m_shadowProg) return;

        // 利用 4 轮实测坐标构造 100% 贴合上下坡与侧倾弯道的阴影切平面
        glm::vec3 fwd = glm::normalize(frontMid - rearMid);
        glm::vec3 right = glm::normalize(((rf - lf) + (rr - lr)) * 0.5f);
        glm::vec3 up = glm::normalize(glm::cross(fwd, right));
        if (up.y < 0.f) up = -up;
        right = glm::normalize(glm::cross(up, fwd));

        // 估算车轮触地平面（轮心下移约 0.31m 并微抬 0.045m 防路面 Z-fighting）
        float const wheelRadius = 0.31f;
        glm::vec3 const groundCenter = centerXZ - up * (wheelRadius - 0.045f);
        glm::vec3 half = car->assetData.metadata.nfs4ModelHalfSize;
        float const shadowW = (half.x > 0.35f) ? (half.x * 2.38f) : (trackWidth * 1.48f);
        float const shadowL = (half.z > 0.80f) ? (half.z * 2.26f) : (wheelbase * 1.72f);

        glm::mat4 model(1.0f);
        model[0] = glm::vec4(right * shadowW, 0.0f);
        model[1] = glm::vec4(up, 0.0f);
        model[2] = glm::vec4(fwd * shadowL, 0.0f);
        model[3] = glm::vec4(groundCenter, 1.0f);
        glm::mat4 const mvp = camera.projectionMatrix * camera.viewMatrix * model;

        float const distFade = 1.0f - glm::smoothstep(kShadowFadeStart, kShadowFadeEnd, camDist);
        float const baseAlpha = fog.isNight ? 0.52f : (fog.roadWetness > 0.5f ? 0.64f : 0.74f);
        float const alpha = baseAlpha * distFade;
        if (alpha < 0.02f) return;

        // 零 glGet* 状态查询：直接切换并恢复主渲染管线标准混合与深度状态
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-2.0f, -2.0f);

        glUseProgram(m_shadowProg);
        glUniformMatrix4fv(m_shadowMvpLoc, 1, GL_FALSE, glm::value_ptr(mvp));
        glUniform1f(m_shadowAlphaLoc, alpha);
        glBindVertexArray(m_shadowVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glUseProgram(0);

        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_TRUE);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }

    void CarRenderer::PrepareCockpit(std::shared_ptr<LibOpenNFS::Car::MetaData::Cockpit const> const &cockpit) {
        if (m_cockpit == cockpit) return;
        m_cockpitModels.clear();
        glDeleteTextures(1, &m_cockpitTexture);
        m_cockpitTexture = 0;
        m_cockpit = cockpit;
        if (!cockpit) return;
        GLint previousTexture{};
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGenTextures(1, &m_cockpitTexture);
        glBindTexture(GL_TEXTURE_2D, m_cockpitTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, cockpit->width, cockpit->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, cockpit->rgba.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, previousTexture);
        for (auto const &mesh : cockpit->meshes) {
            auto &model = m_cockpitModels.emplace_back(mesh);
            model.Enable();
            model.UpdateMatrices();
        }
    }

} // namespace OpenNFS
