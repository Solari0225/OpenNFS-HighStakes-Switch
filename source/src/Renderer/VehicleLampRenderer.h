#pragma once
#include "Shaders/ShaderSet.h"
#include "FogParameters.h"
#include <glm/gtc/type_ptr.hpp>

namespace OpenNFS {
    class VehicleLampRenderer {
      public:
        VehicleLampRenderer() {
            m_shaders.SetVersion("330");
            m_shaders.SetPreambleFile("../shaders/ShaderPreamble.h");
            m_program = m_shaders.AddProgramFromExts({"../shaders/VehicleLamp.vert", "../shaders/VehicleLamp.frag"});
            m_shaders.UpdatePrograms();
            glGenVertexArrays(1, &m_vao);
            CacheUniformLocations();
        }
        ~VehicleLampRenderer() { glDeleteVertexArrays(1, &m_vao); }
        VehicleLampRenderer(VehicleLampRenderer const &) = delete;
        VehicleLampRenderer &operator=(VehicleLampRenderer const &) = delete;

        void Draw(glm::mat4 const &projection, glm::mat4 const &view, glm::vec3 position, glm::vec3 colour,
                  float radius, FogParameters const &fog) const {
            if (!m_program || !*m_program) return;
            // 零 glGetIntegerv / 零 glGetUniformLocation，消除夜间大灯与警灯每帧上千次 GL 状态同步停顿
            glEnable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(GL_ONE, GL_ONE);
            glUseProgram(*m_program);
            glBindVertexArray(m_vao);
            if (m_locProjection >= 0) glUniformMatrix4fv(m_locProjection, 1, GL_FALSE, glm::value_ptr(projection));
            if (m_locView >= 0) glUniformMatrix4fv(m_locView, 1, GL_FALSE, glm::value_ptr(view));
            if (m_locPosition >= 0) glUniform3fv(m_locPosition, 1, glm::value_ptr(position));
            if (m_locLampColour >= 0) glUniform3fv(m_locLampColour, 1, glm::value_ptr(colour));
            if (m_locRadius >= 0) glUniform1f(m_locRadius, radius);
            if (m_locFogEnabled >= 0) glUniform1i(m_locFogEnabled, fog.enabled ? 1 : 0);
            if (m_locFogDistanceScale >= 0) glUniform1f(m_locFogDistanceScale, fog.distanceScale);
            if (m_locGlide3dfx >= 0) glUniform1i(m_locGlide3dfx, fog.glide3dfx ? 1 : 0);
            if (m_locGlideDither >= 0) glUniform1i(m_locGlideDither, fog.glideDither ? 1 : 0);
            if (m_locFogColour >= 0) glUniform3f(m_locFogColour, 0.f, 0.f, 0.f);
            if (m_locFogTable >= 0) glUniform1fv(m_locFogTable, static_cast<GLsizei>(fog.table.size()), fog.table.data());
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDepthMask(GL_TRUE);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glBindVertexArray(0);
            glUseProgram(0);
        }
      private:
        void CacheUniformLocations() {
            if (!m_program || !*m_program) return;
            GLuint const p = *m_program;
            m_locProjection = glGetUniformLocation(p, "projection");
            m_locView = glGetUniformLocation(p, "view");
            m_locPosition = glGetUniformLocation(p, "position");
            m_locLampColour = glGetUniformLocation(p, "lampColour");
            m_locRadius = glGetUniformLocation(p, "radius");
            m_locFogEnabled = glGetUniformLocation(p, "fogEnabled");
            m_locFogDistanceScale = glGetUniformLocation(p, "fogDistanceScale");
            m_locGlide3dfx = glGetUniformLocation(p, "glide3dfx");
            m_locGlideDither = glGetUniformLocation(p, "glideDither");
            m_locFogColour = glGetUniformLocation(p, "fogColour");
            m_locFogTable = glGetUniformLocation(p, "fogTable");
        }
        ShaderSet m_shaders;
        GLuint *m_program{};
        GLuint m_vao{};
        GLint m_locProjection{-1};
        GLint m_locView{-1};
        GLint m_locPosition{-1};
        GLint m_locLampColour{-1};
        GLint m_locRadius{-1};
        GLint m_locFogEnabled{-1};
        GLint m_locFogDistanceScale{-1};
        GLint m_locGlide3dfx{-1};
        GLint m_locGlideDither{-1};
        GLint m_locFogColour{-1};
        GLint m_locFogTable{-1};
    };
}
