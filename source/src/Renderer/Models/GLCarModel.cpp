#include "GLCarModel.h"
#include "../../Util/Utils.h"
#include <algorithm>
#include <cmath>

namespace OpenNFS {
    GLCarModel::GLCarModel(CarGeometry const &geometry, float const specular_damper, float const specular_reflectivity,
                           float const env_reflectivity)
        : GLModel(), CarGeometry(geometry) {
        // Can't call basic constructor as genBuffers() call would run before m_textureIndices was available
        specularDamper = specular_damper;
        specularReflectivity = specular_reflectivity;
        envReflectivity = env_reflectivity;
    }

    GLCarModel::GLCarModel(CarGeometry const &geometry) : GLModel(), CarGeometry(geometry) {
    }

    GLCarModel::GLCarModel(GLCarModel &&other) noexcept
        : GLModel(), CarGeometry(std::move(other)), specularDamper(other.specularDamper), specularReflectivity(other.specularReflectivity),
          envReflectivity(other.envReflectivity), vertexBuffer(other.vertexBuffer), uvBuffer(other.uvBuffer),
          normalBuffer(other.normalBuffer), textureIndexBuffer(other.textureIndexBuffer), polyFlagBuffer(other.polyFlagBuffer),
          m_baseVertices(std::move(other.m_baseVertices)), m_baseNormals(std::move(other.m_baseNormals)),
          m_appliedZones(other.m_appliedZones), m_baseCaptured(other.m_baseCaptured) {
        // Transfer ownership of GL resources
        VertexArrayID = other.VertexArrayID;
        buffersGenerated = other.buffersGenerated;
        enabled = other.enabled;
        ModelMatrix = other.ModelMatrix;
        RotationMatrix = other.RotationMatrix;
        TranslationMatrix = other.TranslationMatrix;
        // Invalidate source
        other.VertexArrayID = 0;
        other.vertexBuffer = 0;
        other.uvBuffer = 0;
        other.normalBuffer = 0;
        other.textureIndexBuffer = 0;
        other.polyFlagBuffer = 0;
        other.buffersGenerated = false;
    }

    GLCarModel &GLCarModel::operator=(GLCarModel &&other) noexcept {
        if (this != &other) {
            // Clean up existing resources
            if (buffersGenerated) {
                glDeleteBuffers(1, &vertexBuffer);
                glDeleteBuffers(1, &uvBuffer);
                glDeleteBuffers(1, &normalBuffer);
                glDeleteBuffers(1, &textureIndexBuffer);
                glDeleteBuffers(1, &polyFlagBuffer);
                glDeleteVertexArrays(1, &VertexArrayID);
            }
            // Move base class
            CarGeometry::operator=(std::move(other));
            // Transfer ownership
            specularDamper = other.specularDamper;
            specularReflectivity = other.specularReflectivity;
            envReflectivity = other.envReflectivity;
            vertexBuffer = other.vertexBuffer;
            uvBuffer = other.uvBuffer;
            normalBuffer = other.normalBuffer;
            textureIndexBuffer = other.textureIndexBuffer;
            polyFlagBuffer = other.polyFlagBuffer;
            VertexArrayID = other.VertexArrayID;
            buffersGenerated = other.buffersGenerated;
            enabled = other.enabled;
            ModelMatrix = other.ModelMatrix;
            RotationMatrix = other.RotationMatrix;
            TranslationMatrix = other.TranslationMatrix;
            // Invalidate source
            other.VertexArrayID = 0;
            other.vertexBuffer = 0;
            other.uvBuffer = 0;
            other.normalBuffer = 0;
            other.textureIndexBuffer = 0;
            other.polyFlagBuffer = 0;
            other.buffersGenerated = false;
            m_baseVertices = std::move(other.m_baseVertices);
            m_baseNormals = std::move(other.m_baseNormals);
            m_appliedZones = other.m_appliedZones;
            m_baseCaptured = other.m_baseCaptured;
            other.m_baseCaptured = false;
        }
        return *this;
    }

    GLCarModel::~GLCarModel() {
        if (buffersGenerated) {
            glDeleteBuffers(1, &vertexBuffer);
            glDeleteBuffers(1, &uvBuffer);
            glDeleteBuffers(1, &normalBuffer);
            glDeleteBuffers(1, &textureIndexBuffer);
            glDeleteBuffers(1, &polyFlagBuffer);
        }
    }

    void GLCarModel::UpdateMatrices() {
        if (!buffersGenerated) {
            buffersGenerated = true;
            CHECK_F(GenBuffers(), "Unable to generate GL Buffers for %s Model", name.c_str());
        }
        RotationMatrix = glm::toMat4(orientation);
        TranslationMatrix = glm::translate(glm::mat4(1.0), position);
        ModelMatrix = TranslationMatrix * RotationMatrix;
    }

    void GLCarModel::Render() {
        if (enabled) {
            glBindVertexArray(VertexArrayID);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m_vertices.size());
            glBindVertexArray(0);
        }
    }

    void GLCarModel::ApplyDamageDeformation(std::array<float, 6> const &zoneDamage, glm::vec3 const &halfExtents) {
        if (!HasDamageMesh() || m_vertices.empty()) return;

        bool changed = false;
        for (int i = 0; i < 6; ++i) {
            if (std::fabs(zoneDamage[i] - m_appliedZones[i]) > 0.003f) {
                changed = true;
                break;
            }
        }
        if (!changed) return;

        if (!m_baseCaptured) {
            m_baseVertices = m_vertices;
            m_baseNormals = m_normals;
            m_baseCaptured = true;
        }

        float const invX = 1.0f / std::max(halfExtents.x, 0.4f);
        float const invZ = 1.0f / std::max(halfExtents.z, 0.8f);
        size_t const count = m_vertices.size();

        for (size_t i = 0; i < count; ++i) {
            glm::vec3 const &v0 = m_baseVertices[i];
            glm::vec3 const &vd = m_damaged_vertices[i];
            // 归一化局部坐标：sideU 0=左,1=右；lenV 0=后,0.5=中,1=前
            float const sideU = std::clamp(0.5f - v0.x * invX * 0.5f, 0.0f, 1.0f);
            float const lenV = std::clamp(0.5f + v0.z * invZ * 0.5f, 0.0f, 1.0f);

            float w = 0.0f;
            if (lenV >= 0.5f) {
                float const t = (lenV - 0.5f) * 2.0f; // 0=中, 1=前
                float const leftW = zoneDamage[2] * (1.0f - t) + zoneDamage[0] * t;
                float const rightW = zoneDamage[3] * (1.0f - t) + zoneDamage[1] * t;
                w = leftW * (1.0f - sideU) + rightW * sideU;
            } else {
                float const t = lenV * 2.0f; // 0=后, 1=中
                float const leftW = zoneDamage[4] * (1.0f - t) + zoneDamage[2] * t;
                float const rightW = zoneDamage[5] * (1.0f - t) + zoneDamage[3] * t;
                w = leftW * (1.0f - sideU) + rightW * sideU;
            }
            w = std::clamp(w, 0.0f, 1.0f);
            // 重度撞击下适度放大视觉凹陷对比，使 720p 下车体变形直观清晰
            float const morph = (w > 0.65f) ? (w * 1.12f) : w;
            m_vertices[i] = v0 + (vd - v0) * morph;
            if (i < m_baseNormals.size() && i < m_damaged_normals.size()) {
                glm::vec3 const blendedN = glm::mix(m_baseNormals[i], m_damaged_normals[i], w);
                float const lenSq = glm::dot(blendedN, blendedN);
                m_normals[i] = (lenSq > 1e-6f) ? (blendedN / std::sqrt(lenSq)) : m_baseNormals[i];
            }
        }

        m_appliedZones = zoneDamage;
        if (buffersGenerated && vertexBuffer && normalBuffer) {
            glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
            glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(m_vertices.size() * sizeof(glm::vec3)), m_vertices.data());
            glBindBuffer(GL_ARRAY_BUFFER, normalBuffer);
            glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(m_normals.size() * sizeof(glm::vec3)), m_normals.data());
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
    }

    void GLCarModel::ResetDamageDeformation() {
        if (!m_baseCaptured) return;
        std::array<float, 6> const zero{};
        ApplyDamageDeformation(zero, glm::vec3(1.f));
    }

    bool GLCarModel::GenBuffers() {
        glGenVertexArrays(1, &VertexArrayID);
        glBindVertexArray(VertexArrayID);

        GLenum const meshUsage = HasDamageMesh() ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW;
        // Verts
        glGenBuffers(1, &vertexBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, m_vertices.size() * sizeof(glm::vec3), m_vertices.data(), meshUsage);
        glVertexAttribPointer(0,              // attribute
                              3,              // size
                              GL_FLOAT,       // type
                              GL_FALSE,       // normalized?
                              0,              // stride
                              (void *)nullptr // array buffer offset
        );
        // 1st attribute buffer : Vertices
        glEnableVertexAttribArray(0);
        // UVs
        glGenBuffers(1, &uvBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, uvBuffer);
        glBufferData(GL_ARRAY_BUFFER, m_uvs.size() * sizeof(glm::vec2), m_uvs.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(1,              // attribute
                              2,              // size
                              GL_FLOAT,       // type
                              GL_FALSE,       // normalized?
                              0,              // stride
                              (void *)nullptr // array buffer offset
        );
        // 2nd attribute buffer : UVs
        glEnableVertexAttribArray(1);
        // Normals
        glGenBuffers(1, &normalBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, normalBuffer);
        glBufferData(GL_ARRAY_BUFFER, m_normals.size() * sizeof(glm::vec3), m_normals.data(), meshUsage);
        glVertexAttribPointer(2,              // attribute
                              3,              // size
                              GL_FLOAT,       // type
                              GL_TRUE,        // normalized?
                              0,              // stride
                              (void *)nullptr // array buffer offset
        );
        // 3rd attribute buffer : Normals
        glEnableVertexAttribArray(2);
        // Texture Indices
        glGenBuffers(1, &textureIndexBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, textureIndexBuffer);
        glBufferData(GL_ARRAY_BUFFER, m_texture_indices.size() * sizeof(unsigned int), m_texture_indices.data(), GL_STATIC_DRAW);
        glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, 0, (void *)nullptr);
        // 4th attribute buffer : Texture Indices
        glEnableVertexAttribArray(3);
        // Polygon Flags
        glGenBuffers(1, &polyFlagBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, polyFlagBuffer);
        glBufferData(GL_ARRAY_BUFFER, m_polygon_flags.size() * sizeof(uint32_t), m_polygon_flags.data(), GL_STATIC_DRAW);
        glVertexAttribIPointer(4, 1, GL_UNSIGNED_INT, 0, (void *)nullptr);
        // 5th attribute buffer : Polygon Flags
        glEnableVertexAttribArray(4);

        glBindVertexArray(0);

        return true;
    }
} // namespace OpenNFS
