#include "GLTexture.h"

#include "../Util/Utils.h"
#include <utility>
#include <algorithm>

namespace OpenNFS {
    GLTexture::GLTexture(LibOpenNFS::TrackTextureAsset texture, std::vector<uint8_t> const &data)
        : texture_asset(std::move(texture)), data(data) {
    }

    GLubyte *GLTexture::GetData() {
        return data.data();
    }

    bool GLTexture::HasCutoutAlpha(uint8_t const threshold) const {
        for (size_t i = 3; i < data.size(); i += 4) {
            if (data[i] < threshold) {
                return true;
            }
        }
        return false;
    }

    GLTexture GLTexture::LoadTexture(NFSVersion const tag, LibOpenNFS::TrackTextureAsset const &source) {
        // If texture asset already has pixel data (from direct FSH loading), use it directly
        if (source.HasPixelData()) {
            return GLTexture(source, source.data);
        }

        auto trackTextureAsset = source; // Fallback dimensions belong to this upload.
        // Legacy path: load from bitmap files
        GLsizei width;
        GLsizei height;
        std::vector<uint8_t> data;

        switch (tag) {
        case NFSVersion::NFS_3: {
            if (!ImageLoader::LoadBmpWithAlpha(trackTextureAsset.fileReference.c_str(), trackTextureAsset.alphaFileReference.c_str(), data,
                                               &width, &height)) {
                LOG(WARNING) << "Texture " << trackTextureAsset.fileReference << " or " << trackTextureAsset.alphaFileReference
                             << " did not load succesfully!";
                // If the texture is missing, load a "MISSING" texture of identical size.
                CHECK_F(ImageLoader::LoadBmpWithAlpha("../resources/misc/missing.bmp", "../resources/misc/missing-a.bmp", data, &width,
                                                      &height),
                        "Even the 'missing' texture is missing!");
                // Override texture with missing texture attributes
                trackTextureAsset.width = width;
                trackTextureAsset.height = height;
            }

            return GLTexture(trackTextureAsset, data);
        }
        case NFSVersion::NFS_2:
        case NFSVersion::NFS_2_SE:
        case NFSVersion::NFS_2_PS1:
        case NFSVersion::NFS_3_PS1: {
            uint8_t const alphaColour = (tag == NFSVersion::NFS_2_SE) ? 248u : 0;
            CHECK_F(ImageLoader::LoadBmpCustomAlpha(trackTextureAsset.fileReference.c_str(), data, &width, &height, alphaColour),
                    "Texture %s did not load successfully!", trackTextureAsset.fileReference.c_str());
            // Write texture asset metadata as NFS2 doesn't populate them directly
            trackTextureAsset.width = width;
            trackTextureAsset.height = height;

            return GLTexture(trackTextureAsset, data);
        }
        case NFSVersion::NFS_4:
            if (!ImageLoader::LoadBmpCustomAlpha(trackTextureAsset.fileReference.c_str(), data, &width, &height, 0)) {
                LOG(WARNING) << "Texture " << trackTextureAsset.fileReference << " or " << trackTextureAsset.alphaFileReference
                             << " did not load succesfully!";
                // If the texture is missing, load a "MISSING" texture of identical size.
                CHECK_F(ImageLoader::LoadBmpWithAlpha("../resources/misc/missing.bmp", "../resources/misc/missing-a.bmp", data, &width,
                                                      &height),
                        "Even the 'missing' texture is missing!");
            }
            // NFS4 doesn't populate width and height from geometry files
            trackTextureAsset.width = width;
            trackTextureAsset.height = height;
            return GLTexture(trackTextureAsset, data);
        default:
            CHECK_F(false, "Trying to load texture from unknown NFS version");
        }
        unreachable();
    }

    GLuint GLTexture::MakeTextureArray(std::map<uint32_t, GLTexture> &textures, bool const repeatable) {
        CHECK_F(!textures.empty(), "Cannot create an empty texture array");
        CHECK_F(textures.rbegin()->first < MAX_TEXTURE_ARRAY_SIZE, "Configured maximum texture array size of %d has been exceeded",
                MAX_TEXTURE_ARRAY_SIZE);

        size_t max_width = 0, max_height = 0;
        GLuint texture_name;

        glGenTextures(1, &texture_name);
        glBindTexture(GL_TEXTURE_2D_ARRAY, texture_name);

        // Match the layer dimensions used to normalize the imported texture UVs.
        for (auto &[id, glTexture] : textures) {
            if (glTexture.texture_asset.width > max_width)
                max_width = glTexture.texture_asset.width;
            if (glTexture.texture_asset.height > max_height)
                max_height = glTexture.texture_asset.height;
        }

        GLsizei mipLevels = 1;
        for (size_t extent = std::max(max_width, max_height); extent > 1; extent /= 2)
            ++mipLevels;
        std::vector<GLubyte> padded(max_width * max_height * 4);

        LOG(INFO) << "Creating texture array with " << (int)textures.size() << " textures, max texture width " << max_width
                  << ", max texture height " << max_height;
        // Asset IDs can be sparse; they remain the layer indices used by the geometry.
        glTexStorage3D(GL_TEXTURE_2D_ARRAY, mipLevels, GL_RGBA8, static_cast<GLsizei>(max_width), static_cast<GLsizei>(max_height),
                       static_cast<GLsizei>(textures.rbegin()->first + 1));

        for (auto &[id, glTexture] : textures) {
            CHECK_F(glTexture.texture_asset.width <= max_width, "Texture %u exceeds maximum specified texture width (%zu) for Array",
                    glTexture.texture_asset.id, max_width);
            CHECK_F(glTexture.texture_asset.height <= max_height, "Texture %u exceeds maximum specified texture height (%zu) for Array",
                    glTexture.texture_asset.id, max_height);

            size_t const width = glTexture.texture_asset.width, height = glTexture.texture_asset.height;
            CHECK_F(width > 0 && height > 0 && glTexture.data.size() >= width * height * 4, "Invalid texture pixel data");
            // Extend RGBA edge texels across the unused part of each layer BEFORE
            // generating mips. Transparent padding otherwise leaks into the image
            // through trilinear/anisotropic filtering and opens holes at alpha test.
            // Copy alpha too: transparency authored inside the image stays intact.
            for (size_t y = 0; y < max_height; ++y) {
                for (size_t x = 0; x < max_width; ++x) {
                    size_t const source = (std::min(y, height - 1) * width + std::min(x, width - 1)) * 4;
                    std::copy_n(glTexture.data.data() + source, 4, padded.data() + (y * max_width + x) * 4);
                }
            }
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, id, static_cast<GLsizei>(max_width), static_cast<GLsizei>(max_height), 1,
                            GL_RGBA, GL_UNSIGNED_BYTE, padded.data());

            // 在 CPU 端显式生成并上传全部 Mipmap 层级，彻底规避 switch-mesa 20.1 对
            // GL_TEXTURE_2D_ARRAY 的 glGenerateMipmap 生成损坏/透明黑层导致远景赛道被 alpha discard 截断的驱动缺陷
            std::vector<GLubyte> prevMip = padded;
            size_t prevW = max_width, prevH = max_height;
            std::vector<GLubyte> nextMip;
            for (GLsizei level = 1; level < mipLevels; ++level) {
                size_t const curW = std::max<size_t>(1, prevW / 2);
                size_t const curH = std::max<size_t>(1, prevH / 2);
                nextMip.resize(curW * curH * 4);
                for (size_t y = 0; y < curH; ++y) {
                    size_t const sy0 = std::min(y * 2, prevH - 1);
                    size_t const sy1 = std::min(y * 2 + 1, prevH - 1);
                    for (size_t x = 0; x < curW; ++x) {
                        size_t const sx0 = std::min(x * 2, prevW - 1);
                        size_t const sx1 = std::min(x * 2 + 1, prevW - 1);
                        size_t const idx[4] = {
                            (sy0 * prevW + sx0) * 4, (sy0 * prevW + sx1) * 4,
                            (sy1 * prevW + sx0) * 4, (sy1 * prevW + sx1) * 4
                        };
                        uint32_t rSum = 0, gSum = 0, bSum = 0, aSum = 0, wSum = 0;
                        uint32_t opaqueCount = 0;
                        uint8_t maxA = 0;
                        for (int k = 0; k < 4; ++k) {
                            uint8_t const a = prevMip[idx[k] + 3];
                            aSum += a;
                            if (a > maxA) maxA = a;
                            if (a >= 128) {
                                ++opaqueCount;
                                rSum += prevMip[idx[k] + 0];
                                gSum += prevMip[idx[k] + 1];
                                bSum += prevMip[idx[k] + 2];
                                ++wSum;
                            }
                        }
                        size_t const dst = (y * curW + x) * 4;
                        if (wSum > 0) {
                            nextMip[dst + 0] = static_cast<GLubyte>(rSum / wSum);
                            nextMip[dst + 1] = static_cast<GLubyte>(gSum / wSum);
                            nextMip[dst + 2] = static_cast<GLubyte>(bSum / wSum);
                        } else {
                            nextMip[dst + 0] = static_cast<GLubyte>((uint32_t(prevMip[idx[0]]) + prevMip[idx[1]] + prevMip[idx[2]] + prevMip[idx[3]]) / 4);
                            nextMip[dst + 1] = static_cast<GLubyte>((uint32_t(prevMip[idx[0]+1]) + prevMip[idx[1]+1] + prevMip[idx[2]+1] + prevMip[idx[3]+1]) / 4);
                            nextMip[dst + 2] = static_cast<GLubyte>((uint32_t(prevMip[idx[0]+2]) + prevMip[idx[1]+2] + prevMip[idx[2]+2] + prevMip[idx[3]+2]) / 4);
                        }
                        // 保覆盖率 Alpha 过滤：避免远处细杆/栅栏在 mip 下采样后 alpha 跌破 0.7 被误丢弃
                        nextMip[dst + 3] = (opaqueCount >= 2) ? maxA : static_cast<GLubyte>(aSum / 4);
                    }
                }
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY, level, 0, 0, id, static_cast<GLsizei>(curW), static_cast<GLsizei>(curH), 1,
                                GL_RGBA, GL_UNSIGNED_BYTE, nextMip.data());
                prevMip.swap(nextMip);
                prevW = curW;
                prevH = curH;
            }

            glTexture.texture_asset.layer = id;
            glTexture.texture_asset.id = texture_name;
        }

        if (repeatable) {
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
        } else {
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }

        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
#ifdef GL_TEXTURE_LOD_BIAS
        // 轻度负 LOD Bias (-0.35)：配合 4x 各向异性过滤，让中远景柏油标线、护栏与路牌显著更锐利不糊
        glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_LOD_BIAS, -0.35f);
#endif
        if (GLEW_EXT_texture_filter_anisotropic) {
            GLfloat maxAniso = 1.f;
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
#ifdef __SWITCH__
            // Switch 端使用 4x AF：路面锐利无糊的同时大幅降低大倾角纹理采样带宽
            glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::clamp(maxAniso, 1.f, 4.f));
#else
            glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::clamp(maxAniso, 1.f, 16.f));
#endif
        }

        // Unbind texture
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

        return texture_name;
    }
} // namespace OpenNFS
