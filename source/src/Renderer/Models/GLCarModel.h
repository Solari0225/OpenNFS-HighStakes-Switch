#pragma once

#include "GLModel.h"
#include <Entities/CarGeometry.h>
#include <array>

namespace OpenNFS {
    class GLCarModel : public GLModel, public LibOpenNFS::CarGeometry {
      public:
        GLCarModel(CarGeometry const &geometry, float specular_damper, float specular_reflectivity, float env_reflectivity);
        explicit GLCarModel(CarGeometry const &geometry);
        GLCarModel() : GLModel() {}
        ~GLCarModel() override;

        // Non-copyable (OpenGL resources)
        GLCarModel(GLCarModel const &) = delete;
        GLCarModel &operator=(GLCarModel const &) = delete;
        // Movable
        GLCarModel(GLCarModel &&other) noexcept;
        GLCarModel &operator=(GLCarModel &&other) noexcept;

        bool GenBuffers() override;
        void UpdateMatrices() override;
        void Render() override;
        void ApplyDamageDeformation(std::array<float, 6> const &zoneDamage, glm::vec3 const &halfExtents);
        void ResetDamageDeformation();
        [[nodiscard]] bool HasDamageMesh() const {
            return !m_damaged_vertices.empty() && m_damaged_vertices.size() == m_vertices.size();
        }

        // Car Display params
        float specularDamper{0.2f};
        float specularReflectivity{0.02f};
        float envReflectivity{0.4f};

      private:
        GLuint vertexBuffer{};
        GLuint uvBuffer{};
        GLuint normalBuffer{};

        // Multitextured Car
        GLuint textureIndexBuffer{};
        // NFS4 Car
        GLuint polyFlagBuffer{};

        // 真 FCE 车损形变状态（脏标记按需 glBufferSubData，无碰撞时 0 开销）
        std::vector<glm::vec3> m_baseVertices;
        std::vector<glm::vec3> m_baseNormals;
        std::array<float, 6> m_appliedZones{};
        bool m_baseCaptured{false};
    };
} // namespace OpenNFS
