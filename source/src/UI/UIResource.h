#pragma once

#include <GL/glew.h>
#include <map>
#include <string>

namespace OpenNFS {
    class UIResource {
      public:
        static std::map<std::string, UIResource> LoadResources(std::string const &resourceFile);
        static UIResource LoadFromArchive(std::string const &archivePath, std::string const &textureName = "");

        GLuint textureID{0};
        int width{0};
        int height{0};
        float visualCenterRatio{0.5f}; // OpenGL 坐标系下亮部可视本体的垂直中心比例 (0=底, 1=顶)
    };
} // namespace OpenNFS
