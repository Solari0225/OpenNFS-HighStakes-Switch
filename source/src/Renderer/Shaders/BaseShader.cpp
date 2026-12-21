#include "BaseShader.h"
#include "../../Config.h"
#include "../../Util/Utils.h"
#include <glm/vec3.hpp>

namespace OpenNFS {
    BaseShader::BaseShader(std::string const &vertex_file_path, std::string const &fragment_file_path) {
        // Prepended to shaders
        m_shaderSet.SetVersion(ONFS_GL_VERSION);

        // File prepended to shaders (after #version)
        m_shaderSet.SetPreambleFile(SHADER_PREAMBLE_PATH);

        m_programID = m_shaderSet.AddProgramFromExts({vertex_file_path, fragment_file_path});
        m_shaderSet.UpdatePrograms();
    }

    BaseShader::BaseShader(std::string const &vertex_file_path, std::string const &geometry_file_path,
                           std::string const &fragment_file_path) {
        // Prepended to shaders
        m_shaderSet.SetVersion(ONFS_GL_VERSION);

        // File prepended to shaders (after #version)
        m_shaderSet.SetPreambleFile(SHADER_PREAMBLE_PATH);

        m_programID = m_shaderSet.AddProgramFromExts({vertex_file_path, geometry_file_path, fragment_file_path});
        m_shaderSet.UpdatePrograms();
    }

    // ShaderSet owns the programs, including replacements created by hot reload.
    BaseShader::~BaseShader() = default;

    void BaseShader::use() const {
        glUseProgram(*m_programID);
    }

    void BaseShader::unbind() {
        glUseProgram(0);
    }

    void BaseShader::cleanup() {
        customCleanup();
    }

    void BaseShader::HotReload() {
#ifdef __SWITCH__
        // Switch 端关闭每帧 SD 卡 stat() 轮询，消除不必要的 I/O 抖动
        return;
#else
        m_shaderSet.UpdatePrograms();
#endif
    }

    void BaseShader::loadFog(FogParameters const &fog) const {
        GLuint const prog = m_programID ? *m_programID : 0;
        if (prog == 0) return;
        if (m_cachedFogProgram != prog) {
            m_cachedFogProgram = prog;
            m_locFogEnabled = glGetUniformLocation(prog, "fogEnabled");
            m_locFogDistanceScale = glGetUniformLocation(prog, "fogDistanceScale");
            m_locGlide3dfx = glGetUniformLocation(prog, "glide3dfx");
            m_locGlideDither = glGetUniformLocation(prog, "glideDither");
            m_locRoadWetness = glGetUniformLocation(prog, "roadWetness");
            m_locIsNight = glGetUniformLocation(prog, "isNight");
            m_locFogColour = glGetUniformLocation(prog, "fogColour");
            m_locFogTable = glGetUniformLocation(prog, "fogTable");
        }
        if (m_locFogEnabled >= 0) glUniform1i(m_locFogEnabled, fog.enabled ? 1 : 0);
        if (m_locFogDistanceScale >= 0) loadFloat(m_locFogDistanceScale, fog.distanceScale);
        if (m_locGlide3dfx >= 0) glUniform1i(m_locGlide3dfx, fog.glide3dfx ? 1 : 0);
        if (m_locGlideDither >= 0) glUniform1i(m_locGlideDither, fog.glideDither ? 1 : 0);
        if (m_locRoadWetness >= 0) loadFloat(m_locRoadWetness, fog.roadWetness);
        if (m_locIsNight >= 0) glUniform1i(m_locIsNight, fog.isNight ? 1 : 0);
        if (fog.enabled) {
            if (m_locFogColour >= 0) loadVec3(m_locFogColour, fog.colour);
            if (m_locFogTable >= 0) glUniform1fv(m_locFogTable, static_cast<GLsizei>(fog.table.size()), fog.table.data());
        }
    }

    void BaseShader::loadMat4(GLint const location, GLfloat const *value) {
        glUniformMatrix4fv(location, 1, GL_FALSE, value);
    }

    void BaseShader::loadMat3(GLint const location, GLfloat const *value) {
        glUniformMatrix3fv(location, 1, GL_FALSE, value);
    }

    void BaseShader::loadUint(GLint const location, GLuint const value) {
        glUniform1ui(location, value);
    }

    void BaseShader::loadVec4(GLint const location, glm::vec4 const value) {
        glUniform4f(location, value.x, value.y, value.z, value.w);
    }

    void BaseShader::loadVec2(GLint const location, glm::vec2 const value) {
        glUniform2f(location, value.x, value.y);
    }

    void BaseShader::loadVec3(GLint const location, glm::vec3 const value) {
        glUniform3f(location, value.x, value.y, value.z);
    }

    void BaseShader::loadFloat(GLint const location, GLfloat const value) {
        glUniform1f(location, value);
    }

    void BaseShader::loadSampler2D(GLint const location, GLint const textureUnit) {
        glUniform1i(location, textureUnit);
    }

    GLint BaseShader::getUniformLocation(std::string const &uniformName) const {
        return glGetUniformLocation(*m_programID, uniformName.c_str());
    }

    void BaseShader::bindAttribute(GLuint const attribute, std::string const &variableName) const {
        glBindAttribLocation(*m_programID, attribute, variableName.c_str());
    }
} // namespace OpenNFS
