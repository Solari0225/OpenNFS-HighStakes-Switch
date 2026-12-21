#pragma once

#include "../Camera/BaseCamera.h"
#include "../Scene/Track.h"
#include "Agents/CarAgent.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <vector>

namespace OpenNFS {
    enum class ReplayCameraMode : int {
        TvTrackside = 0,
        Helicopter = 1,
        Chase = 2
    };

    // 轻量 20Hz 赛中轨迹录制器 + 赛后多机位广播级回放系统（最多 90 秒 / 1800 帧环形缓冲）
    class ReplaySystem {
      public:
        static constexpr float kSampleInterval = 0.05f; // 20 Hz
        static constexpr std::size_t kMaxFrames = 1800; // 90 秒

        void Reset();
        void RecordFrame(float deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers);

        [[nodiscard]] bool HasFrames() const { return m_frames.size() >= 2; }
        [[nodiscard]] bool Active() const { return m_active; }
        [[nodiscard]] bool Paused() const { return m_paused; }
        [[nodiscard]] float Duration() const;
        [[nodiscard]] float PlaybackTime() const { return m_playTime; }
        [[nodiscard]] float SpeedMultiplier() const { return m_speed; }
        [[nodiscard]] ReplayCameraMode CameraMode() const { return m_camMode; }

        bool BeginReplay();
        void ExitReplay();
        void TogglePause() { m_paused = !m_paused; }
        void Restart() { m_playTime = 0.f; m_paused = false; }
        void StepSpeed(int delta);
        void CycleCamera();

        // 推进回放进度并将各车插值位姿同步至渲染网格，同时更新回放相机矩阵
        void UpdatePlayback(float deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers,
                            std::shared_ptr<Track> const &track, BaseCamera &outCamera);

        // 1999 原版风格 VHS / Broadcast 赛后回放控制条 HUD
        void DrawHud() const;

      private:
        struct CarPose {
            glm::vec3 pos{};
            glm::quat rot{1, 0, 0, 0};
            float speedKph{0.f};
            bool headlights{false};
            bool siren{false};
        };

        struct Frame {
            float time{0.f};
            std::vector<CarPose> cars;
        };

        std::vector<Frame> m_frames;
        float m_recordAccum{0.f};
        float m_recordTime{0.f};

        bool m_active{false};
        bool m_paused{false};
        float m_playTime{0.f};
        float m_speed{1.0f};
        ReplayCameraMode m_camMode{ReplayCameraMode::TvTrackside};
        glm::vec3 m_tvAnchorPos{0.f};
        float m_tvAnchorTimer{0.f};
        bool m_tvAnchorInit{false};
        float m_heliAngle{0.f};
    };
} // namespace OpenNFS
