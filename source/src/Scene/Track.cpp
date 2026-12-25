#include "Track.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <unordered_set>

#include "Common/TextureUtils.h"

namespace OpenNFS {
    Track::Track(LibOpenNFS::Track track) : m_assets(std::move(track)), cullTree(kCullTreeInitialSize) {
        assetPath = TRACK_PATH + magic_enum::enum_name(m_assets.nfsVersion).data() + "/" + m_assets.name;
        // 先加载贴图以识别透明镂空纹理，便于静态合批时精准分离纯不透明与镂空三角面，唤醒硬件 Early-Z
        this->_LoadTextures();
        this->_GenerateEntities();
        this->_GenerateSpline();
        this->_GenerateAabbTree();
    }

    Track::~Track() {
        glDeleteTextures(1, &textureArrayID);
    }

    void Track::_LoadTextures() {
        // Only extract textures if they weren't loaded directly from FSH
        // Check if any texture asset has pixel data - if so, skip extraction
        bool const hasDirectPixelData = !m_assets.trackTextureAssets.empty() && m_assets.trackTextureAssets.begin()->second.HasPixelData();
        if (!hasDirectPixelData) {
            CHECK_F(LibOpenNFS::TextureUtils::ExtractTrackTextures(m_assets.basePath, m_assets.name, m_assets.nfsVersion, assetPath),
                    "Could not extract %s texture pack", m_assets.name.c_str());
        }

        // Load textures into GL objects
        for (auto &[id, trackTextureAsset] : m_assets.trackTextureAssets) {
            textureMap[id] = GLTexture::LoadTexture(m_assets.nfsVersion, trackTextureAsset);
        }
        textureArrayID = GLTexture::MakeTextureArray(textureMap, false);
    }

    void Track::_GenerateEntities() {
        perTrackblockEntities.resize(m_assets.trackBlocks.size());
        for (auto &trackBlock : m_assets.trackBlocks) {
            for (auto &trackObject : trackBlock.objects) {
                // Animated entities go to the global vector
                auto &entityList{trackObject.animKeyframes.empty() ? perTrackblockEntities.at(trackBlock.id) : globalEntities};
                entityList.emplace_back(std::make_shared<Entity>(trackObject));
            }
            for (auto &trackSurface : trackBlock.track) {
                perTrackblockEntities.at(trackBlock.id).emplace_back(std::make_shared<Entity>(trackSurface));
            }
            for (auto &trackLane : trackBlock.lanes) {
                perTrackblockEntities.at(trackBlock.id).emplace_back(std::make_shared<Entity>(trackLane));
            }
            for (auto &trackLight : trackBlock.lights) {
                perTrackblockEntities.at(trackBlock.id).emplace_back(std::make_shared<Entity>(trackLight));
            }
        }
        for (auto &trackGlobalObject : m_assets.globalObjects) {
            globalEntities.emplace_back(std::make_shared<Entity>(trackGlobalObject));
        }

        // 将静态不透明赛道几何按空间分块合批，大幅减少 VAO/VBO 创建与 Draw Call
        this->_BuildStaticBatches();

        // 仅为动态、动画、半透明或未合批的实体生成独立 GL 缓冲
        for (auto const &trackBlockEntities : perTrackblockEntities) {
            for (auto const &entity : trackBlockEntities) {
                if (!entity->Batched()) {
                    entity->Model().Enable();
                    entity->UpdateMatrices();
                }
            }
        }
        for (auto const &globalEntity : globalEntities) {
            if (!globalEntity->Batched()) {
                globalEntity->Model().Enable();
                globalEntity->UpdateMatrices();
            }
        }
    }

    void Track::_BuildStaticBatches() {
        auto isBatchable = [](std::shared_ptr<Entity> const &entity) {
            if (!entity || entity->Dynamic()) return false;
            if (entity->Type() == LibOpenNFS::EntityType::LIGHT || entity->Type() == LibOpenNFS::EntityType::SOUND) return false;
            if (entity->Blend() != LibOpenNFS::TrackBlend::Opaque) return false;
            if (entity->HasVertexAnimation()) return false;
            auto const &m = entity->Model();
            if (!m.textureAnimations.empty() || m.m_vertices.empty()) return false;
            if (m.m_uvs.size() != m.m_vertices.size() || m.m_normals.size() != m.m_vertices.size() ||
                m.m_textureIndices.size() != m.m_vertices.size() || m.m_shadingData.size() != m.m_vertices.size() ||
                m.m_debugData.size() != m.m_vertices.size()) {
                return false;
            }
            return true;
        };

        // 扫描所有已加载贴图，识别含透明/半透明像素的镂空贴图（树叶、围栏、广告牌等）
        std::unordered_set<uint32_t> cutoutTexIds;
        for (auto const &[id, glTex] : textureMap) {
            if (glTex.HasCutoutAlpha(220)) {
                cutoutTexIds.insert(id);
            }
        }
        auto isCutoutTex = [&](uint32_t const texId) -> bool {
            if (textureMap.find(texId) == textureMap.end()) return true;
            return cutoutTexIds.find(texId) != cutoutTexIds.end();
        };

        struct BatchBuilder {
            std::vector<glm::vec3> vertices;
            std::vector<glm::vec2> uvs;
            std::vector<glm::vec3> normals;
            std::vector<uint32_t> texIndices;
            std::vector<glm::vec4> shading;
            std::vector<uint32_t> debugData;
            glm::vec3 minPt{FLT_MAX};
            glm::vec3 maxPt{-FLT_MAX};

            void PushVertex(glm::vec3 const &wp, glm::vec2 const &uv, glm::vec3 const &nrm,
                            uint32_t const texId, glm::vec4 const &shade, uint32_t const dbg) {
                if (std::isfinite(wp.x) && std::isfinite(wp.y) && std::isfinite(wp.z) &&
                    std::fabs(wp.x) < 1e5f && std::fabs(wp.y) < 1e5f && std::fabs(wp.z) < 1e5f) {
                    minPt = glm::min(minPt, wp);
                    maxPt = glm::max(maxPt, wp);
                }
                vertices.push_back(wp);
                uvs.push_back(uv);
                normals.push_back(nrm);
                texIndices.push_back(texId);
                shading.push_back(shade);
                debugData.push_back(dbg);
            }

            StaticBatch Build(bool const cutout) const {
                StaticBatch batch;
                if (vertices.empty()) return batch;
                glm::vec3 const pad{8.0f, 8.0f, 8.0f};
                batch.bounds = AABB(minPt - pad, maxPt + pad, glm::vec3(0.0f));
                batch.center = (minPt + maxPt) * 0.5f;
                batch.radius = glm::length((maxPt - minPt) * 0.5f) + 8.0f;
                batch.vertexCount = static_cast<GLsizei>(vertices.size());
                batch.hasCutout = cutout;

                glGenVertexArrays(1, &batch.vao);
                glBindVertexArray(batch.vao);
                glGenBuffers(static_cast<GLsizei>(batch.vbos.size()), batch.vbos.data());

                glBindBuffer(GL_ARRAY_BUFFER, batch.vbos[0]);
                glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
                glEnableVertexAttribArray(0);

                glBindBuffer(GL_ARRAY_BUFFER, batch.vbos[1]);
                glBufferData(GL_ARRAY_BUFFER, uvs.size() * sizeof(glm::vec2), uvs.data(), GL_STATIC_DRAW);
                glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
                glEnableVertexAttribArray(1);

                glBindBuffer(GL_ARRAY_BUFFER, batch.vbos[2]);
                glBufferData(GL_ARRAY_BUFFER, normals.size() * sizeof(glm::vec3), normals.data(), GL_STATIC_DRAW);
                glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
                glEnableVertexAttribArray(2);

                glBindBuffer(GL_ARRAY_BUFFER, batch.vbos[3]);
                glBufferData(GL_ARRAY_BUFFER, texIndices.size() * sizeof(uint32_t), texIndices.data(), GL_STATIC_DRAW);
                glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, 0, nullptr);
                glEnableVertexAttribArray(3);

                glBindBuffer(GL_ARRAY_BUFFER, batch.vbos[4]);
                glBufferData(GL_ARRAY_BUFFER, shading.size() * sizeof(glm::vec4), shading.data(), GL_STATIC_DRAW);
                glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
                glEnableVertexAttribArray(4);

                glBindBuffer(GL_ARRAY_BUFFER, batch.vbos[5]);
                glBufferData(GL_ARRAY_BUFFER, debugData.size() * sizeof(uint32_t), debugData.data(), GL_STATIC_DRAW);
                glVertexAttribIPointer(5, 1, GL_UNSIGNED_INT, 0, nullptr);
                glEnableVertexAttribArray(5);

                glBindVertexArray(0);
                return batch;
            }
        };

        auto appendEntitySplit = [&](Entity &entity, BatchBuilder &opaqueBuilder, BatchBuilder &cutoutBuilder) {
            auto &m = entity.Model();
            glm::mat4 const modelMtx = glm::translate(glm::mat4(1.0f), m.position) * glm::mat4_cast(m.orientation);
            glm::mat3 const normalMtx = glm::mat3(modelMtx);
            m.ModelMatrix = modelMtx;
            std::size_t const count = m.m_vertices.size();

            if (count % 3 != 0) {
                for (std::size_t i = 0; i < count; ++i) {
                    glm::vec3 const wp = glm::vec3(modelMtx * glm::vec4(m.m_vertices[i], 1.0f));
                    cutoutBuilder.PushVertex(wp, m.m_uvs[i], normalMtx * m.m_normals[i],
                                             m.m_textureIndices[i], m.m_shadingData[i], m.m_debugData[i]);
                }
                entity.SetBatched(true);
                return;
            }

            for (std::size_t i = 0; i < count; i += 3) {
                bool const triCutout =
                    isCutoutTex(m.m_textureIndices[i]) || isCutoutTex(m.m_textureIndices[i + 1]) || isCutoutTex(m.m_textureIndices[i + 2]) ||
                    m.m_shadingData[i].a < 0.15f || m.m_shadingData[i + 1].a < 0.15f || m.m_shadingData[i + 2].a < 0.15f;
                BatchBuilder &dst = triCutout ? cutoutBuilder : opaqueBuilder;
                for (std::size_t k = 0; k < 3; ++k) {
                    std::size_t const idx = i + k;
                    glm::vec3 const wp = glm::vec3(modelMtx * glm::vec4(m.m_vertices[idx], 1.0f));
                    dst.PushVertex(wp, m.m_uvs[idx], normalMtx * m.m_normals[idx],
                                   m.m_textureIndices[idx], m.m_shadingData[idx], m.m_debugData[idx]);
                }
            }
            entity.SetBatched(true);
        };

        // 更精细的空间分块粒度（4 块/批），显著提升视锥剔除率并支持不透明批次按近→远排序
        constexpr std::size_t kBlocksPerBatch = 4;
        std::size_t batchedEntityCount = 0;
        std::size_t skippedEntityCount = 0;
        std::size_t skippedDynamic = 0, skippedLight = 0, skippedBlend = 0, skippedAnim = 0, skippedMismatch = 0;
        std::size_t opaqueBatches = 0, cutoutBatches = 0;
        std::size_t opaqueVerts = 0, cutoutVerts = 0;

        for (std::size_t start = 0; start < perTrackblockEntities.size(); start += kBlocksPerBatch) {
            BatchBuilder opaqueBuilder;
            BatchBuilder cutoutBuilder;
            std::size_t const end = std::min(perTrackblockEntities.size(), start + kBlocksPerBatch);
            for (std::size_t b = start; b < end; ++b) {
                for (auto const &entity : perTrackblockEntities[b]) {
                    if (isBatchable(entity)) {
                        appendEntitySplit(*entity, opaqueBuilder, cutoutBuilder);
                        ++batchedEntityCount;
                    } else if (entity) {
                        ++skippedEntityCount;
                        if (entity->Dynamic()) ++skippedDynamic;
                        else if (entity->Type() == LibOpenNFS::EntityType::LIGHT || entity->Type() == LibOpenNFS::EntityType::SOUND) ++skippedLight;
                        else if (entity->Blend() != LibOpenNFS::TrackBlend::Opaque) ++skippedBlend;
                        else if (entity->HasVertexAnimation() || !entity->Model().textureAnimations.empty()) ++skippedAnim;
                        else ++skippedMismatch;
                    }
                }
            }
            if (!opaqueBuilder.vertices.empty()) {
                opaqueVerts += opaqueBuilder.vertices.size();
                ++opaqueBatches;
                staticBatches.push_back(opaqueBuilder.Build(false));
            }
            if (!cutoutBuilder.vertices.empty()) {
                cutoutVerts += cutoutBuilder.vertices.size();
                ++cutoutBatches;
                staticBatches.push_back(cutoutBuilder.Build(true));
            }
        }

        // 仅对静态 perTrackblockEntities 合批；globalEntities 含 NFS4 动画景观，保留走原路径
        LOG(INFO) << "Built " << staticBatches.size() << " static track batches (opaque=" << opaqueBatches
                  << " [" << opaqueVerts << "v], cutout=" << cutoutBatches << " [" << cutoutVerts << "v], cutoutTex="
                  << cutoutTexIds.size() << "/" << textureMap.size() << ") from " << batchedEntityCount
                  << " entities, skipped=" << skippedEntityCount
                  << " (dyn=" << skippedDynamic << " light=" << skippedLight << " blend=" << skippedBlend
                  << " anim=" << skippedAnim << " mis=" << skippedMismatch << ")";
    }

    void Track::_GenerateSpline() {
        // Build a spline through the center of the track
        std::vector<glm::vec3> cameraPoints;
        cameraPoints.reserve(m_assets.trackBlocks.size());
        for (auto &trackBlock : m_assets.trackBlocks) {
            cameraPoints.emplace_back(trackBlock.position.x, trackBlock.position.y + 0.2, trackBlock.position.z);
        }
        centerSpline = HermiteCurve(cameraPoints, 0.1f, 0.0f);
    }

    void Track::_GenerateAabbTree() {
        // 仅将未合批实体（灯光、动态道具、动画/半透明实体）放入 cullTree，大幅减轻每帧遍历开销
        for (auto const &trackBlockEntities : perTrackblockEntities) {
            for (auto const &entity : trackBlockEntities) {
                if (!entity->Batched()) {
                    cullTree.insertObject(entity);
                }
            }
        }
        for (auto const &globalEntity : globalEntities) {
            if (!globalEntity->Batched()) {
                cullTree.insertObject(globalEntity);
            }
        }
    }
} // namespace OpenNFS
