#pragma once

#include "../Audio/AudioOutput.h"
#include "../UI/UIResource.h"
#include <GL/glew.h>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <vector>

namespace OpenNFS {
    // 1999 原版 EA Madcow (.mad: MADk / MADm / MADe + SCHl/SCDl EA ADPCM 立体声音轨)
    // 零第三方依赖实时解码器，支持全屏过场 CG 与菜单内嵌动态视频墙播放。
    class EaMadPlayer {
      public:
        EaMadPlayer();
        ~EaMadPlayer();

        EaMadPlayer(EaMadPlayer const &) = delete;
        EaMadPlayer &operator=(EaMadPlayer const &) = delete;

        bool Open(std::filesystem::path const &path, bool loop = false, bool withAudio = true);
        void Close();

        // 按帧间隔推进视频解码并更新 OpenGL 纹理；播放结束（非循环）时返回 false。
        bool Update(float deltaTime);

        [[nodiscard]] bool IsOpen() const { return m_isOpen; }
        [[nodiscard]] bool IsFinished() const { return m_finished; }
        [[nodiscard]] int Width() const { return m_width; }
        [[nodiscard]] int Height() const { return m_height; }
        [[nodiscard]] UIResource TextureResource() const { return UIResource{m_textureId, m_width, m_height}; }
        [[nodiscard]] int DecodedFrames() const { return m_decodedFrames; }

      private:
        class MadAudioSource;

        bool _DecodeNextVideoFrame();
        bool _DecodeVideoChunk(uint32_t tag, std::vector<uint8_t> const &payload);
        void _ProcessAudioHeader(std::vector<uint8_t> const &payload);
        void _ProcessAudioData(std::vector<uint8_t> const &payload);
        void _UploadRgbaFrame();
        void _ResetStreamToStart();

        std::ifstream m_file;
        std::filesystem::path m_path;
        uint64_t m_fileSize{0};
        bool m_isOpen{false};
        bool m_loop{false};
        bool m_withAudio{true};
        bool m_finished{false};

        int m_width{0};
        int m_height{0};
        float m_frameDuration{1.f / 15.f};
        float m_accumulator{0.f};
        int m_decodedFrames{0};

        // YUV 4:2:0 帧缓冲（当前帧 + 参考帧）与 RGBA 上传缓冲
        std::vector<uint8_t> m_curY, m_curU, m_curV;
        std::vector<uint8_t> m_refY, m_refU, m_refV;
        std::vector<uint8_t> m_rgba;
        GLuint m_textureId{0};
        int m_texWidth{0};
        int m_texHeight{0};

        // 内嵌音频流状态（SCHl / SCDl）
        uint32_t m_audioSampleRate{22050};
        uint32_t m_audioChannels{2};
        uint32_t m_audioCodec{7};
        uint32_t m_audioBits{16};
        // 严格保持 source 先声明、output 后声明，保证析构时先停设备再删源
        std::unique_ptr<MadAudioSource> m_audioSource;
        std::unique_ptr<AudioOutput> m_audioOutput;
    };
} // namespace OpenNFS
