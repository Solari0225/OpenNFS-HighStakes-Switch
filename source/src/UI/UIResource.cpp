#include "UIResource.h"
#include "../Util/ImageLoader.h"

#include <fstream>
#include <g3log/g3log.hpp>
#include <json/json.hpp>
#include <Shared/FSH/FshArchive.h>

namespace OpenNFS {
    namespace {
        float ComputeVisualCenterRatio(std::vector<uint8_t> const &rgba, int const w, int const h) {
            if (w <= 0 || h <= 0 || rgba.size() < static_cast<std::size_t>(w) * h * 4) return 0.5f;
            int topRow = h;
            int botRow = -1;
            int const minRowHits = std::max(2, w / 24);
            for (int y = 0; y < h; ++y) {
                int hits = 0;
                for (int x = 0; x < w; ++x) {
                    std::size_t const idx = (static_cast<std::size_t>(y) * w + x) * 4;
                    unsigned const sum = unsigned(rgba[idx]) + unsigned(rgba[idx + 1]) + unsigned(rgba[idx + 2]);
                    if (rgba[idx + 3] > 180 && sum > 35) ++hits;
                }
                if (hits >= minRowHits) {
                    if (y < topRow) topRow = y;
                    if (y > botRow) botRow = y;
                }
            }
            if (botRow < topRow) return 0.5f;
            float const glTop = static_cast<float>(h - topRow);
            float const glBot = static_cast<float>(h - (botRow + 1));
            return std::clamp((glTop + glBot) * 0.5f / static_cast<float>(h), 0.15f, 0.85f);
        }
    } // namespace

    std::map<std::string, UIResource> UIResource::LoadResources(std::string const &resourceFile) {
        std::ifstream file(resourceFile);
        CHECK_F(file.is_open(), "Couldn't open menu resource file %s", resourceFile.c_str());
        nlohmann::json document;
        file >> document;
        std::map<std::string, UIResource> resources;
        std::map<std::string, LibOpenNFS::Shared::FshArchive> archives;
        for (auto const &entry : document.at("resources")) {
            std::string const name = entry.at("name");
            if (resources.contains(name)) {
                LOG(WARNING) << "Duplicate UI resource: " << name;
                continue;
            }
            UIResource resource{};
            if (entry.contains("archive")) {
                std::string const path = entry.at("archive");
                auto [it, inserted] = archives.try_emplace(path);
                if (inserted && !it->second.Load(path)) {
                    LOG(WARNING) << "Cannot load menu archive: " << path << ": " << it->second.LastError();
                }
                auto const *texture = it->second.GetTexture(entry.at("texture").get<std::string>());
                if (!texture) {
                    LOG(WARNING) << "Missing menu texture: " << name;
                    continue;
                }
                auto pixels = texture->ToRGBA();
                bool anyNonZeroAlpha = false;
                for (std::size_t i = 3; i < pixels.size(); i += 4) {
                    if (pixels[i] != 0) {
                        anyNonZeroAlpha = true;
                        break;
                    }
                }
                if (!anyNonZeroAlpha) {
                    for (std::size_t i = 3; i < pixels.size(); i += 4) {
                        pixels[i] = 255;
                    }
                }
                if (entry.value("colorkeyBlack", false)) {
                    for (std::size_t i = 0; i < pixels.size(); i += 4) {
                        unsigned const lum = std::max({pixels[i], pixels[i + 1], pixels[i + 2]});
                        if (lum <= 10u) pixels[i + 3] = 0;
                    }
                }
                resource.width = texture->Width();
                resource.height = texture->Height();
                resource.visualCenterRatio = ComputeVisualCenterRatio(pixels, resource.width, resource.height);
                glGenTextures(1, &resource.textureID);
                glBindTexture(GL_TEXTURE_2D, resource.textureID);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, resource.width, resource.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                glBindTexture(GL_TEXTURE_2D, 0);
            } else {
                resource.textureID = ImageLoader::LoadImage(entry.at("path"), &resource.width, &resource.height,
                                                          GL_CLAMP_TO_EDGE, GL_LINEAR);
            }
            resources.emplace(name, resource);
        }
        return resources;
    }

    UIResource UIResource::LoadFromArchive(std::string const &archivePath, std::string const &textureName) {
        UIResource resource{0, 0, 0};
        LibOpenNFS::Shared::FshArchive archive;
        if (!archive.Load(archivePath)) {
            return resource;
        }
        LibOpenNFS::Shared::FshTexture const *texture = nullptr;
        if (!textureName.empty()) {
            texture = archive.GetTexture(textureName);
        }
        if (!texture && !archive.Textures().empty()) {
            texture = &archive.Textures().front();
        }
        if (!texture || texture->Width() <= 0 || texture->Height() <= 0) {
            return resource;
        }
        auto pixels = texture->ToRGBA();
        // 原版 EA 0x7d (XRGB8888) 实车幻灯片常带全 0 Alpha 通道，自动补为不透明 255
        bool anyNonZeroAlpha = false;
        for (std::size_t i = 3; i < pixels.size(); i += 4) {
            if (pixels[i] != 0) {
                anyNonZeroAlpha = true;
                break;
            }
        }
        if (!anyNonZeroAlpha) {
            for (std::size_t i = 3; i < pixels.size(); i += 4) {
                pixels[i] = 255;
            }
        }
        resource.width = texture->Width();
        resource.height = texture->Height();
        glGenTextures(1, &resource.textureID);
        glBindTexture(GL_TEXTURE_2D, resource.textureID);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, resource.width, resource.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glBindTexture(GL_TEXTURE_2D, 0);
        return resource;
    }
} // namespace OpenNFS
