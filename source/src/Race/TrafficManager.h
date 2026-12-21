#pragma once

#include "../Physics/Car.h"
#include "../Scene/Track.h"
#include "Agents/CarAgent.h"
#include <functional>
#include <memory>
#include <vector>

namespace OpenNFS {
    // 1999 原版 NFS4 民用交通车流系统（双向巡航：同向右车道 + 迎面对向左车道 + 3D 实时碰撞）
    class TrafficManager {
      public:
        using CollisionCallback = std::function<void(float intensity)>;

        TrafficManager(std::shared_ptr<Track> const &track, bool enabled, bool night);

        void Update(float deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers,
                    CollisionCallback const &onPlayerImpact = {});

        [[nodiscard]] bool Active() const { return !m_units.empty(); }
        [[nodiscard]] std::vector<std::shared_ptr<Car>> const &RenderCars() const { return m_renderCars; }

      private:
        struct TrafficUnit {
            std::shared_ptr<Car> car;
            double distance{0.0};
            float speedMps{15.f};
            float targetSpeedMps{15.f};
            float laneFraction{0.48f}; // +右侧同向, -左侧对向
            bool oncoming{false};
            float spinAngle{0.f};
            float stunTimer{0.f};
            float hitCooldown{0.f};
        };

        void _PoseUnit(TrafficUnit &u, float wheelSpinDelta);

        std::shared_ptr<Track> m_track;
        std::vector<double> m_cumDist;
        double m_loopLength{0.0};
        std::vector<TrafficUnit> m_units;
        std::vector<std::shared_ptr<Car>> m_renderCars;
        float m_wheelSpin{0.f};
    };
} // namespace OpenNFS
