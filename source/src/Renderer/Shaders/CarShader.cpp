#include "CarShader.h"

namespace OpenNFS {
    std::string const vertexSrc = "../shaders/CarShader.vert";
    std::string const fragSrc = "../shaders/CarShader.frag";

    CarShader::CarShader() : BaseShader(vertexSrc, fragSrc) {
        CarShader::bindAttributes();
        CarShader::getAllUniformLocations();
        loadEnvMapTextureData();
    }

    void CarShader::setShowroom(bool enabled) const {
        loadUint(showroomLocation, enabled);
    }

    void CarShader::setUseShadows(bool enabled) const {
        loadUint(useShadowsLocation, enabled);
    }

    void CarShader::loadDepthBias(float metres) const {
        loadFloat(depthBiasLocation, metres);
    }

    void CarShader::loadCarColour(glm::vec4 const colour, glm::vec4 const colour_secondary) const {
        loadVec4(colourLocation, colour);
        loadVec4(colourSecondaryLocation, colour_secondary);
    }

    void CarShader::loadPaintPalette(glm::vec4 codes, glm::vec4 interior, glm::vec4 driver) const {
        loadVec4(paintCodesLocation, codes);
        loadVec4(interiorColourLocation, interior);
        loadVec4(driverColourLocation, driver);
    }

    void CarShader::loadCarTexture(GLuint const textureID) const {
        loadSampler2D(carTextureLocation, 1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, textureID);
    }

    void CarShader::loadLights(std::vector<LibOpenNFS::BaseLight const *> const &lights) const {
#ifdef __SWITCH__
        constexpr int kMaxCarLights = 3;
#else
        constexpr int kMaxCarLights = MAX_CAR_CONTRIB_LIGHTS;
#endif
        int count = 0;
        for (size_t i = 0; i < lights.size() && count < kMaxCarLights; ++i) {
            if (!lights[i]->active) continue;
            float const lumSq = glm::dot(glm::vec3(lights[i]->colour), glm::vec3(lights[i]->colour));
            if (i > 0 && lumSq < 0.0025f) continue;
            loadVec3(lightPositionLocation[count], lights[i]->position);
            loadVec4(lightColourLocation[count], lights[i]->colour);
            loadVec3(attenuationLocation[count], lights[i]->attenuation);
            ++count;
        }
        glUniform1i(activeLightCountLocation, count);
    }

    void CarShader::loadSpecular(float const damper, float const reflectivity, float const env_reflectivity) const {
        loadFloat(shineDamperLocation, damper);
        loadFloat(reflectivityLocation, reflectivity);
        loadFloat(envReflectivityLocation, env_reflectivity);
    }

    void CarShader::loadProjectionViewMatrices(glm::mat4 const &projection, glm::mat4 const &view) const {
        loadMat4(viewMatrixLocation, &view[0][0]);
        loadMat4(projectionMatrixLocation, &projection[0][0]);
    }

    void CarShader::loadCameraPosition(glm::vec3 const &cameraPosition) const {
        if (cameraPositionLocation >= 0) loadVec3(cameraPositionLocation, cameraPosition);
    }

    void CarShader::loadTransformationMatrix(glm::mat4 const &transformation) const {
        loadMat4(transformationMatrixLocation, &transformation[0][0]);
    }

    void CarShader::bindTextureArray(GLuint const textureArrayID) const {
        loadSampler2D(carTextureArrayLocation, 0);
        loadSampler2D(carTextureLocation, 1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, textureArrayID);
    }

    void CarShader::setMultiTextured(bool const multiTextured) const {
        loadUint(isMultiTexturedLocation, multiTextured);
    }

    void CarShader::setPolyFlagged(bool const polyFlagged) const {
        loadUint(hasPolyFlagsLocation, polyFlagged);
    }

    void CarShader::loadEnvironmentMapTexture() const {
        loadSampler2D(envMapTextureLocation, 2);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, envMapTextureID);
    }

    void CarShader::loadCascadeData(CascadeData const &cascadeData) const {
        for (int i = 0; i < CSM_NUM_CASCADES; ++i) {
            loadMat4(lightSpaceMatricesLocation[i], &cascadeData.lightSpaceMatrices[i][0][0]);
        }
        glUniform1fv(cascadePlaneDistancesLocation, CSM_NUM_CASCADES, cascadeData.cascadePlaneDistances.data());
    }

    void CarShader::loadShadowMapTextureArray(GLuint const shadowMapTextureArrayID) const {
        loadSampler2D(shadowMapArrayLocation, 3);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMapTextureArrayID);
    }

    void CarShader::bindAttributes() {
        bindAttribute(0, "vertexPosition_modelspace");
        bindAttribute(1, "vertexUV");
        bindAttribute(2, "normal");
        bindAttribute(3, "textureIndex");
        bindAttribute(4, "polygonFlag");
    }

    void CarShader::getAllUniformLocations() {
        // Get handles for uniforms
        transformationMatrixLocation = getUniformLocation("transformationMatrix");
        projectionMatrixLocation = getUniformLocation("projectionMatrix");
        viewMatrixLocation = getUniformLocation("viewMatrix");
        envMapTextureLocation = getUniformLocation("envMapTextureSampler");
        carTextureLocation = getUniformLocation("carTextureSampler");
        colourLocation = getUniformLocation("carColour");
        colourSecondaryLocation = getUniformLocation("carSecondaryColour");
        paintCodesLocation = getUniformLocation("paintAlphaCodes");
        interiorColourLocation = getUniformLocation("carInteriorColour");
        driverColourLocation = getUniformLocation("carDriverColour");

        for (int i = 0; i < MAX_CAR_CONTRIB_LIGHTS; ++i) {
            lightPositionLocation[i] = getUniformLocation("lightPosition[" + std::to_string(i) + "]");
            lightColourLocation[i] = getUniformLocation("lightColour[" + std::to_string(i) + "]");
            attenuationLocation[i] = getUniformLocation("attenuation[" + std::to_string(i) + "]");
        }
        activeLightCountLocation = getUniformLocation("activeLightCount");

        shineDamperLocation = getUniformLocation("shineDamper");
        reflectivityLocation = getUniformLocation("reflectivity");
        envReflectivityLocation = getUniformLocation("envReflectivity");
        carTextureArrayLocation = getUniformLocation("textureArray");
        isMultiTexturedLocation = getUniformLocation("multiTextured");
        hasPolyFlagsLocation = getUniformLocation("polyFlagged");

        // CSM uniforms
        for (int i = 0; i < CSM_NUM_CASCADES; ++i) {
            lightSpaceMatricesLocation[i] = getUniformLocation("lightSpaceMatrices[" + std::to_string(i) + "]");
        }
        cascadePlaneDistancesLocation = getUniformLocation("cascadePlaneDistances");
        shadowMapArrayLocation = getUniformLocation("shadowMapArray");
        showroomLocation = getUniformLocation("showroom");
        useShadowsLocation = getUniformLocation("useShadows");
        depthBiasLocation = getUniformLocation("depthBiasMetres");
        cameraPositionLocation = getUniformLocation("cameraPosition");
    }

    void CarShader::customCleanup() {
        glDeleteTextures(1, &envMapTextureID);
    }

    void CarShader::SetEnvironmentMap(LibOpenNFS::Shared::SkyImage const &image) {
        if (!image.width || !image.height || image.rgba.size() != std::size_t(image.width) * image.height * 4) return;
        GLint previous;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        glBindTexture(GL_TEXTURE_2D, envMapTextureID);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, previous);
    }

    void CarShader::loadEnvMapTextureData() {
        std::string const filename{"../resources/misc/sky_textures/CHRD.BMP"};
        int width, height;
        envMapTextureID = ImageLoader::LoadImage(filename, &width, &height, GL_CLAMP_TO_EDGE, GL_LINEAR);
    }
} // namespace OpenNFS
