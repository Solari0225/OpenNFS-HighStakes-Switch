#pragma once

#include <Entities/Track.h>
#include <vector>

#include "../Physics/AABBTree.h"
#include "../Renderer/GLTexture.h"
#include "../Renderer/HermiteCurve.h"
#include "Entity.h"

namespace OpenNFS {
    class Track {
        // Assets outlive all instances which refer to their geometry.
        LibOpenNFS::Track m_assets;
        static constexpr uint32_t kCullTreeInitialSize{50000};

      public:
        explicit Track(LibOpenNFS::Track track);
        LibOpenNFS::Track const &Assets() const { return m_assets; }
        Track(Track const &) = delete;
        Track &operator=(Track const &) = delete;
        Track() : cullTree(kCullTreeInitialSize) {
        }
        ~Track();

        // GL 3D Render Data
        struct StaticBatch {
            AABB bounds{};
            glm::vec3 center{};
            float radius{0.f};
            GLuint vao{0};
            std::array<GLuint, 6> vbos{};
            GLsizei vertexCount{0};
            bool hasCutout{false};

            StaticBatch() = default;
            StaticBatch(StaticBatch const &) = delete;
            StaticBatch &operator=(StaticBatch const &) = delete;
            StaticBatch(StaticBatch &&other) noexcept
                : bounds(other.bounds), center(other.center), radius(other.radius),
                  vao(other.vao), vbos(other.vbos), vertexCount(other.vertexCount), hasCutout(other.hasCutout) {
                other.vao = 0;
                other.vbos.fill(0);
                other.vertexCount = 0;
                other.hasCutout = false;
            }
            StaticBatch &operator=(StaticBatch &&other) noexcept {
                if (this != &other) {
                    Release();
                    bounds = other.bounds;
                    center = other.center;
                    radius = other.radius;
                    vao = other.vao;
                    vbos = other.vbos;
                    vertexCount = other.vertexCount;
                    hasCutout = other.hasCutout;
                    other.vao = 0;
                    other.vbos.fill(0);
                    other.vertexCount = 0;
                    other.hasCutout = false;
                }
                return *this;
            }
            ~StaticBatch() { Release(); }
            void Release() {
                if (vao) {
                    glDeleteBuffers(static_cast<GLsizei>(vbos.size()), vbos.data());
                    glDeleteVertexArrays(1, &vao);
                    vao = 0;
                    vbos.fill(0);
                    vertexCount = 0;
                    hasCutout = false;
                }
            }
        };

        HermiteCurve centerSpline;
        GLuint textureArrayID{0};
        std::vector<StaticBatch> staticBatches;
        std::vector<std::vector<std::shared_ptr<Entity>>>
            perTrackblockEntities; // [Trackblock 0: [entity 0, entity 1, ...], Trackblock 1: [entity X, ...]]
        std::vector<std::shared_ptr<Entity>> globalEntities;
        AABBTree cullTree;

      private:
        void _LoadTextures();
        void _GenerateEntities();
        void _BuildStaticBatches();
        void _GenerateSpline();
        void _GenerateAabbTree();

        std::string assetPath;
        std::map<uint32_t, GLTexture> textureMap;
    };
} // namespace OpenNFS