#include "Track.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "Common/TextureUtils.h"

namespace OpenNFS {
    Track::Track(LibOpenNFS::Track track) : m_assets(std::move(track)), cullTree(kCullTreeInitialSize) {
        assetPath = TRACK_PATH + magic_enum::enum_name(m_assets.nfsVersion).data() + "/" + m_assets.name;
        this->_GenerateEntities();
        this->_LoadTextures();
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

        struct BatchBuilder {
            std::vector<glm::vec3> vertices;
            std::vector<glm::vec2> uvs;
            std::vector<glm::vec3> normals;
            std::vector<uint32_t> texIndices;
            std::vector<glm::vec4> shading;
            std::vector<uint32_t> debugData;
            glm::vec3 minPt{FLT_MAX};
            glm::vec3 maxPt{-FLT_MAX};

            void Append(Entity &entity) {
                auto &m = entity.Model();
                glm::mat4 const modelMtx = glm::translate(glm::mat4(1.0f), m.position) * glm::mat4_cast(m.orientation);
                glm::mat3 const normalMtx = glm::mat3(modelMtx);
                m.ModelMatrix = modelMtx;
                std::size_t const count = m.m_vertices.size();
                vertices.reserve(vertices.size() + count);
                uvs.reserve(uvs.size() + count);
                normals.reserve(normals.size() + count);
                texIndices.reserve(texIndices.size() + count);
                shading.reserve(shading.size() + count);
                debugData.reserve(debugData.size() + count);

                for (std::size_t i = 0; i < count; ++i) {
                    glm::vec3 const wp = glm::vec3(modelMtx * glm::vec4(m.m_vertices[i], 1.0f));
                    if (std::isfinite(wp.x) && std::isfinite(wp.y) && std::isfinite(wp.z) &&
                        std::fabs(wp.x) < 1e5f && std::fabs(wp.y) < 1e5f && std::fabs(wp.z) < 1e5f) {
                        minPt = glm::min(minPt, wp);
                        maxPt = glm::max(maxPt, wp);
                    }
                    vertices.push_back(wp);
                    uvs.push_back(m.m_uvs[i]);
                    normals.push_back(normalMtx * m.m_normals[i]);
                    texIndices.push_back(m.m_textureIndices[i]);
                    shading.push_back(m.m_shadingData[i]);
                    debugData.push_back(m.m_debugData[i]);
                }
                entity.SetBatched(true);
            }

            StaticBatch Build() const {
                StaticBatch batch;
                if (vertices.empty()) return batch;
                glm::vec3 const pad{8.0f, 8.0f, 8.0f};
                batch.bounds = AABB(minPt - pad, maxPt + pad, glm::vec3(0.0f));
                batch.center = (minPt + maxPt) * 0.5f;
                batch.radius = glm::length((maxPt - minPt) * 0.5f) + 8.0f;
                batch.vertexCount = static_cast<GLsizei>(vertices.size());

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

        constexpr std::size_t kBlocksPerBatch = 8;
        std::size_t batchedEntityCount = 0;
        std::size_t skippedEntityCount = 0;
        std::size_t skippedDynamic = 0, skippedLight = 0, skippedBlend = 0, skippedAnim = 0, skippedMismatch = 0;
        std::size_t totalBatchedVerts = 0;

        for (std::size_t start = 0; start < perTrackblockEntities.size(); start += kBlocksPerBatch) {
            BatchBuilder builder;
            std::size_t const end = std::min(perTrackblockEntities.size(), start + kBlocksPerBatch);
            for (std::size_t b = start; b < end; ++b) {
                for (auto const &entity : perTrackblockEntities[b]) {
                    if (isBatchable(entity)) {
                        builder.Append(*entity);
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
            if (!builder.vertices.empty()) {
                totalBatchedVerts += builder.vertices.size();
                staticBatches.push_back(builder.Build());
            }
        }

        // 仅对静态 perTrackblockEntities 合批；globalEntities 含 NFS4 动画景观，保留走原路径
        LOG(INFO) << "Built " << staticBatches.size() << " static track batches from " << batchedEntityCount
                  << " entities (" << totalBatchedVerts << " vertices), skipped=" << skippedEntityCount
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
