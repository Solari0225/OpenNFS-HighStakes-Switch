#pragma once
#include "Shaders/ShaderSet.h"
#include "FogParameters.h"
#include "../Camera/BaseCamera.h"
#include "../Race/VehicleParticles.h"

namespace OpenNFS {
    class VehicleParticleRenderer {
      public:
        VehicleParticleRenderer();
        ~VehicleParticleRenderer();
        VehicleParticleRenderer(VehicleParticleRenderer const &) = delete;
        VehicleParticleRenderer &operator=(VehicleParticleRenderer const &) = delete;
        void Render(BaseCamera const &camera, VehicleParticles const &particles, FogParameters const &fog);
      private:
        struct Vertex { glm::vec3 position, uv; glm::vec4 colour; float additive; };
        struct SortedParticle { VehicleParticle const *p; float depth; float screenFill; };
        void Load(LibOpenNFS::ParticleAssets const &assets);
        ShaderSet m_shaders;
        GLuint *m_program{};
        GLuint m_texture{}, m_vao{}, m_buffer{};
        GLint m_locViewProj{-1}, m_locView{-1}, m_locSprites{-1};
        GLint m_locFogEnabled{-1}, m_locFogDistScale{-1}, m_locGlide3dfx{-1}, m_locGlideDither{-1};
        GLint m_locFogColour{-1}, m_locFogTable{-1};
        std::vector<SortedParticle> m_sortedBuf;
        std::vector<Vertex> m_verticesBuf;
        size_t m_bufferCapacity{0};
    };
}
