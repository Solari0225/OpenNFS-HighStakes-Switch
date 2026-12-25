#pragma once

#include <Entities/BaseLight.h>

#include "../Camera/BaseCamera.h"
#include "../Config.h"
#include "../Race/Agents/CarAgent.h"
#include "../Scene/Track.h"
#include "Shaders/BillboardShader.h"
#include "Shaders/TrackShader.h"

namespace OpenNFS {
    class TrackRenderer {
      public:
        explicit TrackRenderer();
        ~TrackRenderer();

        // Delete copy operations (we manage OpenGL resources)
        TrackRenderer(TrackRenderer const &) = delete;
        TrackRenderer &operator=(TrackRenderer const &) = delete;

        void Render(std::vector<std::shared_ptr<CarAgent>> const &racers, BaseCamera const &camera, GLuint trackTextureArrayID,
                    std::vector<std::shared_ptr<Entity>> const &visibleEntities, std::vector<LibOpenNFS::BaseLight const *> const &lights,
                    ParamData const &userParams, GLuint depthTextureID, float ambientFactor, FogParameters const &fog = {},
                    std::vector<Track::StaticBatch> const *staticBatches = nullptr, bool isMirror = false);
        void RenderLights(BaseCamera const &camera, std::vector<LibOpenNFS::BaseLight const *> const &lights, bool isMirror = false);
        void RenderAdditive(BaseCamera const &camera, GLuint texture, std::vector<std::shared_ptr<Entity>> const &visibleEntities,
                            FogParameters const &fog);

      private:
        void InitLightQuadBuffers();

        // Create and compile our GLSL programs from the shaders
        TrackShader m_trackOpaqueShader{true};
        TrackShader m_trackShader{false};
        BillboardShader m_billboardShader;

        // Light billboard quad buffers
        GLuint m_lightQuadVAO = 0;
        GLuint m_lightQuadVBO = 0;
    };
} // namespace OpenNFS
