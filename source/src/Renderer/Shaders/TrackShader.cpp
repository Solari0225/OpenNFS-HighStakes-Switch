#include "TrackShader.h"

namespace OpenNFS {
    std::string const vertexSrc = "../shaders/TrackShader.vert";
    std::string const fragSrc = "../shaders/TrackShader.frag";
    std::string const opaqueFragSrc = "../shaders/TrackOpaqueShader.frag";

    TrackShader::TrackShader(bool const opaqueFastPath)
        : BaseShader(vertexSrc, opaqueFastPath ? opaqueFragSrc : fragSrc) {
        TrackShader::bindAttributes();
        TrackShader::getAllUniformLocations();
    }

    void TrackShader::bindAttributes() {
        bindAttribute(0, "vertexPosition_modelspace");
        bindAttribute(1, "vertexUV");
        bindAttribute(2, "textureIndex");
        bindAttribute(3, "nfsData");
        bindAttribute(4, "normal");
        bindAttribute(5, "debugData");
    }

    void TrackShader::getAllUniformLocations() {
        // Get handles for uniforms
        transformationMatrixLocation = getUniformLocation("transformationMatrix");
        projectionMatrixLocation = getUniformLocation("projectionMatrix");
        viewMatrixLocation = getUniformLocation("viewMatrix");
        trackTextureArrayLocation = getUniformLocation("textureArray");
        shineDamperLocation = getUniformLocation("shineDamper");
        reflectivityLocation = getUniformLocation("reflectivity");
        additiveLocation = getUniformLocation("additiveGeometry");
        useClassicLocation = getUniformLocation("useClassic");
        useShadowsLocation = getUniformLocation("useShadows");
        shadowMapTextureLocation = getUniformLocation("shadowMap");
        shadowMapArrayLocation = getUniformLocation("shadowMapArray");
        ambientFactorLocation = getUniformLocation("ambientFactor");
        cameraPositionLocation = getUniformLocation("cameraPosition");

        for (int i = 0; i < MAX_TRACK_CONTRIB_LIGHTS; ++i) {
            lightPositionLocation[i] = getUniformLocation("lightPosition[" + std::to_string(i) + "]");
            lightColourLocation[i] = getUniformLocation("lightColour[" + std::to_string(i) + "]");
            attenuationLocation[i] = getUniformLocation("attenuation[" + std::to_string(i) + "]");
        }
        activeLightCountLocation = getUniformLocation("activeLightCount");
        for (int i = 0; i < MAX_SPOTLIGHTS; ++i) {
            spotlightPositionLocation[i] = getUniformLocation("spotlightPosition[" + std::to_string(i) + "]");
            spotlightColourLocation[i] = getUniformLocation("spotlightColour[" + std::to_string(i) + "]");
            spotlightDirectionLocation[i] = getUniformLocation("spotlightDirection[" + std::to_string(i) + "]");
            spotlightInnerCutOffLocation[i] = getUniformLocation("spotlightInnerCutOff[" + std::to_string(i) + "]");
            spotlightOuterCutOffLocation[i] = getUniformLocation("spotlightOuterCutOff[" + std::to_string(i) + "]");
        }
        activeSpotlightCountLocation = getUniformLocation("activeSpotlightCount");

        // CSM uniforms
        for (int i = 0; i < CSM_NUM_CASCADES; ++i) {
            lightSpaceMatricesLocation[i] = getUniformLocation("lightSpaceMatrices[" + std::to_string(i) + "]");
        }
        cascadePlaneDistancesLocation = getUniformLocation("cascadePlaneDistances");
    }

    void TrackShader::customCleanup() {
    }

    void TrackShader::bindTextureArray(GLuint const textureArrayID) const {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, textureArrayID);
        glUniform1i(trackTextureArrayLocation, 0);
    }

    void TrackShader::loadLights(std::vector<LibOpenNFS::BaseLight const *> const &lights) const {
#ifdef __SWITCH__
        // Switch 端主视口保留 1 盏预归一化太阳/月光 + 3 盏最近有效点光（路灯/警灯），兼顾光照氛围与 Tegra X1 60 FPS
        constexpr int kMaxLights = 4;
#else
        constexpr int kMaxLights = MAX_TRACK_CONTRIB_LIGHTS;
#endif
        int count = 0;
        for (size_t i = 0; i < lights.size() && count < kMaxLights; ++i) {
            if (!lights[i]->active) continue;
            // 过滤掉无贡献的黑灯，避免片元着色器白跑循环（但始终保留槽位 0 给主方向太阳/月光）
            float const lumSq = glm::dot(glm::vec3(lights[i]->colour), glm::vec3(lights[i]->colour));
            if (i > 0 && lumSq < 0.0025f) continue;
            glm::vec3 pos = lights[i]->position;
            if (count == 0) {
                float const len = glm::length(pos);
                pos = len > 1e-4f ? (pos / len) : glm::vec3(0.f, 1.f, 0.f);
            }
            loadVec3(lightPositionLocation[count], pos);
            loadVec4(lightColourLocation[count], lights[i]->colour);
            loadVec3(attenuationLocation[count], lights[i]->attenuation);
            ++count;
        }
        glUniform1i(activeLightCountLocation, count);
    }

    void TrackShader::loadSpotlights(std::vector<Spotlight> const &spotlights) const {
        int const count = static_cast<int>(std::min<size_t>(spotlights.size(), MAX_SPOTLIGHTS));
        for (int i = 0; i < count; ++i) {
            loadVec3(spotlightPositionLocation[i], spotlights[i].position);
            loadVec3(spotlightColourLocation[i], spotlights[i].colour);
            // CPU 端预归一化聚光灯方向，避免片元着色器每像素每灯调用 normalize()
            float const dirLen = glm::length(spotlights[i].direction);
            glm::vec3 const normDir = dirLen > 1e-4f ? (spotlights[i].direction / dirLen) : glm::vec3(0.f, 0.f, -1.f);
            loadVec3(spotlightDirectionLocation[i], normDir);
            loadFloat(spotlightInnerCutOffLocation[i], spotlights[i].innerCutOff);
            loadFloat(spotlightOuterCutOffLocation[i], spotlights[i].outerCutOff);
        }
        glUniform1i(activeSpotlightCountLocation, count);
    }

    void TrackShader::setAdditive(bool additive) const {
        if (additiveLocation >= 0) {
            glUniform1i(additiveLocation, additive);
        }
    }

    void TrackShader::setClassic(bool const useClassic) const {
        loadUint(useClassicLocation, useClassic);
    }

    void TrackShader::setUseShadows(bool const enabled) const {
        loadUint(useShadowsLocation, enabled);
    }

    void TrackShader::loadSpecular(float const damper, float const reflectivity) const {
        loadFloat(shineDamperLocation, damper);
        loadFloat(reflectivityLocation, reflectivity);
    }

    void TrackShader::loadProjectionViewMatrices(glm::mat4 const &projection, glm::mat4 const &view) const {
        loadMat4(viewMatrixLocation, &view[0][0]);
        loadMat4(projectionMatrixLocation, &projection[0][0]);
    }

    void TrackShader::loadCameraPosition(glm::vec3 const &cameraPosition) const {
        loadVec3(cameraPositionLocation, cameraPosition);
    }

    void TrackShader::loadTransformMatrix(glm::mat4 const &transformation) const {
        loadMat4(transformationMatrixLocation, &transformation[0][0]);
    }

    void TrackShader::loadShadowMapTexture(GLuint const shadowMapTextureID) const {
        loadSampler2D(shadowMapTextureLocation, 1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowMapTextureID);
    }

    void TrackShader::loadShadowMapTextureArray(GLuint const shadowMapTextureArrayID) const {
        loadSampler2D(shadowMapArrayLocation, 1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMapTextureArrayID);
    }

    void TrackShader::loadCascadeData(CascadeData const &cascadeData) const {
        for (int i = 0; i < CSM_NUM_CASCADES; ++i) {
            loadMat4(lightSpaceMatricesLocation[i], &cascadeData.lightSpaceMatrices[i][0][0]);
        }
        glUniform1fv(cascadePlaneDistancesLocation, CSM_NUM_CASCADES, cascadeData.cascadePlaneDistances.data());
    }

    void TrackShader::loadAmbientFactor(float const ambientFactor) const {
        loadFloat(ambientFactorLocation, ambientFactor);
    }

} // namespace OpenNFS
