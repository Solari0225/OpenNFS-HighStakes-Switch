#pragma once
#include <filesystem>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace OpenNFS {
    // Device-independent file selection; playback owns a worker and PCM queue.
    // Public methods are called from the main thread. Destruction stops both
    // device and worker before their buffers and decoder are released.
    class StreamingMusic {
      public:
        struct Segment {
            std::filesystem::path path;
            std::uint64_t offset{};
            bool sequential{true};
        };
        using SegmentSelection = std::function<Segment()>;
        explicit StreamingMusic(SegmentSelection selectNext, float volume = .35f);
        using Selection=std::function<std::filesystem::path()>;
        // Invoked by the decoding worker at song boundaries, never the device callback.
        explicit StreamingMusic(Selection selectNext,float volume=0.35f);
        explicit StreamingMusic(std::vector<std::filesystem::path> playlist,float volume=0.35f);
        ~StreamingMusic();
        // 异步无阻塞切换播放曲池：主线程零 I/O、零线程 join，由后台音频解码线程无缝切轨
        void SwitchSelection(Selection selectNext);
        void SetPaused(bool paused);
        void SetVolume(float volume);
        std::string Error() const;
        std::uint64_t PlayedFrames() const;
      private:
        struct Playback;
        std::unique_ptr<Playback> m_playback;
    };
}
