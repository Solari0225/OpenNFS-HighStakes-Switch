#pragma once

#include "../Physics/Car.h"
#include "../Scene/Track.h"
#include "Agents/CarAgent.h"
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace OpenNFS {
    // 1999 原版 NFS4 民用交通车流系统（双向巡航 + 真实网格 2D SAT 有向包围盒精确碰撞与防穿模分离）
    class TrafficManager {
      public:
        using CollisionCallback = std::function<void(float intensity)>;

        struct LocalCarBox {
            glm::vec3 center{0.f, 0.45f, 0.f};
            glm::vec3 half{0.88f, 0.72f, 2.20f};
        };

        TrafficManager(std::shared_ptr<Track> const &track, bool enabled, bool night);

        void Update(float deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers,
                    CollisionCallback const &onPlayerImpact = {});

        [[nodiscard]] bool Active() const { return !m_units.empty(); }
        [[nodiscard]] std::vector<std::shared_ptr<Car>> const &RenderCars() const { return m_renderCars; }

      private:
        struct TrafficUnit {
            std::shared_ptr<Car> car;
            LocalCarBox box;
            double distance{0.0};
            float speedMps{15.f};
            float targetSpeedMps{15.f};
            float laneFraction{0.48f}; // +右侧同向, -左侧对向
            bool oncoming{false};
            glm::vec3 velocityWorld{0.f};
            float spinAngle{0.f};
            float stunTimer{0.f};
            float hitCooldown{0.f};
        };

        static LocalCarBox ComputeCarLocalBox(Car const &car);
        LocalCarBox const &GetCachedRacerBox(Car const &car);
        void _PoseUnit(TrafficUnit &u, float wheelSpinDelta);

        std::shared_ptr<Track> m_track;
        std::vector<double> m_cumDist;
        double m_loopLength{0.0};
        std::vector<TrafficUnit> m_units;
        std::vector<std::shared_ptr<Car>> m_renderCars;
        std::unordered_map<Car const *, LocalCarBox> m_racerBoxCache;
        float m_wheelSpin{0.f};
    };
} // namespace OpenNFS
