#include "BillboardShader.h"
#include <algorithm>
#include <cmath>

namespace OpenNFS {
    std::string const vertexSrc = "../shaders/BillboardShader.vert";
    std::string const fragSrc = "../shaders/BillboardShader.frag";

    BillboardShader::BillboardShader() : BaseShader(vertexSrc, fragSrc) {
        BillboardShader::bindAttributes();
        BillboardShader::getAllUniformLocations();
        load_bmp_texture();
    }

    void BillboardShader::bindAttributes() {
        bindAttribute(0, "vertexPosition_modelspace");
        bindAttribute(1, "vertexUV");
    }

    void BillboardShader::getAllUniformLocations() {
        projectionMatrixLocation = getUniformLocation("projectionMatrix");
        viewMatrixLocation = getUniformLocation("viewMatrix");
        boardTextureLocation = getUniformLocation("boardTextureSampler");
        lightColourLocation = getUniformLocation("lightColour");
        billboardPosLocation = getUniformLocation("billboardPos");
    }

    void BillboardShader::loadBillboardTexture() const {
        loadSampler2D(boardTextureLocation, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textureID);
    }

    void BillboardShader::loadLight(LibOpenNFS::TrackLight const *light) const {
        loadVec4(lightColourLocation, light->colour);
        loadVec3(billboardPosLocation, light->position);
        loadBillboardTexture();
    }

    void BillboardShader::loadMatrices(glm::mat4 const &projection, glm::mat4 const &view) const {
        loadMat4(viewMatrixLocation, &view[0][0]);
        loadMat4(projectionMatrixLocation, &projection[0][0]);
    }

    void BillboardShader::customCleanup() {
        glDeleteTextures(1, &textureID);
    }

    void BillboardShader::load_bmp_texture() {
        std::vector<uint8_t> data;
        GLsizei width = 0;
        GLsizei height = 0;

        bool loaded = ImageLoader::LoadBmpWithAlpha("../resources/sfx/0004.BMP", "../resources/sfx/0004-a.BMP", data, &width, &height);
        if (!loaded || width <= 0 || height <= 0 || data.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4) {
            // 缺失 NFS3 路灯光晕贴图时，程序化生成柔和径向发光光晕贴图，彻底消除路灯黑方块
            width = 64;
            height = 64;
            data.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    float const dx = (static_cast<float>(x) + 0.5f) / static_cast<float>(width) * 2.0f - 1.0f;
                    float const dy = (static_cast<float>(y) + 0.5f) / static_cast<float>(height) * 2.0f - 1.0f;
                    float const dist = std::sqrt(dx * dx + dy * dy);
                    float const falloff = std::clamp(1.0f - dist, 0.0f, 1.0f);
                    float const glow = falloff * falloff * falloff;
                    uint8_t const v = static_cast<uint8_t>(std::clamp(glow * 255.0f, 0.0f, 255.0f));
                    size_t const idx = static_cast<size_t>(y * width + x) * 4;
                    data[idx + 0] = v;
                    data[idx + 1] = v;
                    data[idx + 2] = v;
                    data[idx + 3] = v;
                }
            }
        }
        glGenTextures(1, &textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    }
} // namespace OpenNFS
