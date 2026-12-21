#include "TrafficManager.h"
#include "../Loaders/CarLoader.h"
#include "../Util/Logger.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/quaternion.hpp>

namespace OpenNFS {
    TrafficManager::TrafficManager(std::shared_ptr<Track> const &track, bool const enabled, bool const night)
        : m_track(track) {
        if (!enabled || !m_track || m_track->Assets().nfsVersion != NFSVersion::NFS_4) return;
        auto const &road = m_track->Assets().virtualRoad;
        if (road.size() < 24) return;

        m_cumDist.reserve(road.size() + 1);
        m_cumDist.push_back(0.0);
        for (std::size_t i = 0; i < road.size(); ++i) {
            m_cumDist.push_back(m_cumDist.back() + glm::distance(road[i].position, road[(i + 1) % road.size()].position));
        }
        m_loopLength = m_cumDist.back();
        if (m_loopLength < 200.0) return;

        // 从原版 16 种民用交通车中精选 6 种典型车型，兼顾多样性与 60 FPS 流畅内存占用
        static constexpr std::array<char const *, 8> kTrafficPool{
            "traffic/sedan4", "traffic/suv", "traffic/pickup", "traffic/wagon",
            "traffic/hatchbk", "traffic/minivan", "traffic/sedan2", "traffic/bus"
        };

        // 3 辆同向（右侧车道）+ 3 辆迎面对向（左侧车道），拉开适当起步距避免发车格碰撞
        constexpr std::array<double, 6> kSpawnOffsets{140.0, 260.0, 460.0, 720.0, 1020.0, 1380.0};
        constexpr std::array<bool, 6> kOncoming{true, false, true, false, true, false};
        constexpr std::array<float, 6> kBaseSpeeds{16.5f, 15.0f, 18.0f, 14.5f, 17.5f, 13.5f};

        for (std::size_t i = 0; i < kSpawnOffsets.size(); ++i) {
            std::shared_ptr<Car> car;
            for (std::size_t attempt = 0; attempt < kTrafficPool.size(); ++attempt) {
                char const *id = kTrafficPool[(i + attempt) % kTrafficPool.size()];
                try {
                    car = CarLoader::LoadCar(NFSVersion::NFS_4, id);
                    if (car) break;
                } catch (...) {}
            }
            if (!car) continue;

            car->vehicleState.headlightsActive = night || kOncoming[i];
            car->vehicleState.brakePedal = 0.f;
            TrafficUnit u;
            u.car = car;
            u.distance = std::fmod(kSpawnOffsets[i], m_loopLength);
            u.oncoming = kOncoming[i];
            u.laneFraction = u.oncoming ? -0.46f : 0.46f;
            u.targetSpeedMps = kBaseSpeeds[i];
            u.speedMps = u.targetSpeedMps;
            _PoseUnit(u, 0.f);

            m_renderCars.push_back(car);
            m_units.push_back(std::move(u));
        }
        LOG(INFO) << "[TrafficManager] Spawned " << m_units.size() << " original NFS4 civilian traffic vehicles";
    }

    void TrafficManager::_PoseUnit(TrafficUnit &u, float const wheelSpinDelta) {
        auto const &road = m_track->Assets().virtualRoad;
        if (road.size() < 2 || !u.car) return;

        double d = std::fmod(u.distance, m_loopLength);
        if (d < 0.0) d += m_loopLength;

        auto it = std::upper_bound(m_cumDist.begin(), m_cumDist.end(), d);
        std::size_t idx = (it == m_cumDist.begin()) ? 0 : static_cast<std::size_t>(std::distance(m_cumDist.begin(), it) - 1);
        if (idx >= road.size()) idx = road.size() - 1;
        std::size_t const next = (idx + 1) % road.size();
        double const segLen = std::max(0.01, m_cumDist[idx + 1] - m_cumDist[idx]);
        float const t = static_cast<float>(std::clamp((d - m_cumDist[idx]) / segLen, 0.0, 1.0));

        auto const &a = road[idx];
        auto const &b = road[next];
        glm::vec3 const center = glm::mix(a.position, b.position, t);
        glm::vec3 up = glm::mix(a.normal, b.normal, t);
        if (glm::length(up) < 1e-4f) up = glm::vec3(0, 1, 0);
        else up = glm::normalize(up);

        glm::vec3 fwd = glm::mix(a.forward, b.forward, t);
        if (glm::length(fwd) < 1e-4f) fwd = glm::vec3(0, 0, 1);
        else fwd = glm::normalize(fwd);

        // 坐标系中 cross(up, fwd) 指向道路左侧，故取反作为道路右侧，确保同向靠右、迎面靠左
        glm::vec3 right = glm::cross(fwd, up);
        if (glm::length(right) < 1e-4f) right = glm::vec3(1, 0, 0);
        else right = glm::normalize(right);

        // 沿道路左右宽度的半幅车道行驶
        float const halfWidth = u.laneFraction >= 0.f
            ? std::clamp(glm::length(glm::mix(a.rightWall, b.rightWall, t)), 3.2f, 9.0f)
            : std::clamp(glm::length(glm::mix(a.leftWall, b.leftWall, t)), 3.2f, 9.0f);
        float const lateral = (u.laneFraction >= 0.f ? 1.f : -1.f) * std::min(halfWidth * 0.46f, 3.1f);

        glm::vec3 const carFwd = u.oncoming ? -fwd : fwd;
        glm::vec3 const carRight = glm::normalize(glm::cross(up, carFwd));
        glm::mat3 basis(carRight, up, carFwd);
        glm::quat orient = glm::quat_cast(basis);
        if (std::fabs(u.spinAngle) > 0.001f) {
            orient = glm::angleAxis(u.spinAngle, up) * orient;
        }
        glm::vec3 const pos = center + right * lateral + up * 0.42f;

        btTransform tf;
        tf.setOrigin(btVector3(pos.x, pos.y, pos.z));
        tf.setRotation(btQuaternion(orient.x, orient.y, orient.z, orient.w));
        u.car->UpdateMeshesToTransform(tf, true);
        (void)wheelSpinDelta;
    }

    void TrafficManager::Update(float const deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers,
                                CollisionCallback const &onPlayerImpact) {
        if (m_units.empty() || deltaTime <= 0.f) return;
        m_wheelSpin += deltaTime * 8.f;
        bool const allowCollision = (m_wheelSpin > 28.f); // 起跑 3.5 秒内免碰撞保护

        for (auto &u : m_units) {
            if (u.hitCooldown > 0.f) u.hitCooldown = std::max(0.f, u.hitCooldown - deltaTime);
            if (u.stunTimer > 0.f) {
                u.stunTimer = std::max(0.f, u.stunTimer - deltaTime);
                u.speedMps = std::max(0.f, u.speedMps - 14.f * deltaTime);
                u.spinAngle *= std::max(0.f, 1.f - 2.2f * deltaTime);
                u.car->vehicleState.brakePedal = 1.f;
            } else {
                u.speedMps += (u.targetSpeedMps - u.speedMps) * std::min(1.f, deltaTime * 1.4f);
                u.spinAngle *= std::max(0.f, 1.f - 4.0f * deltaTime);
                u.car->vehicleState.brakePedal = 0.f;
            }

            double const dir = u.oncoming ? -1.0 : 1.0;
            u.distance += dir * static_cast<double>(u.speedMps * deltaTime);
            _PoseUnit(u, deltaTime);

            // 与玩家及赛车的轻量 3D 实时碰撞检测
            if (!allowCollision || u.hitCooldown > 0.f) continue;
            glm::vec3 const tPos = u.car->carBodyModel.position;
            for (std::size_t rIdx = 0; rIdx < racers.size(); ++rIdx) {
                auto &rCar = *racers[rIdx]->vehicle;
                glm::vec3 const rPos = rCar.carBodyModel.position;
                glm::vec3 const diff = rPos - tPos;
                float const horizSq = diff.x * diff.x + diff.z * diff.z;
                if (horizSq < 7.8f && std::fabs(diff.y) < 2.2f) {
                    u.hitCooldown = 0.85f;
                    u.stunTimer = 2.6f;
                    u.spinAngle = (diff.x >= 0.f ? 0.35f : -0.35f);
                    float const rSpeed = std::abs(rCar.GetSpeedKmHour());
                    float const impactIntensity = std::clamp((rSpeed + (u.oncoming ? 50.f : 15.f)) / 180.f, 0.25f, 1.0f);

                    if (auto *sim = rCar.GetNFS4Simulation()) {
                        // 真实动量衰减 + 侧面弹开 + 车头/侧翼形变损伤
                        sim->state.collision.body.velocity.x *= 0.55f;
                        sim->state.collision.body.velocity.z *= 0.55f;
                        float const dLen = std::max(0.1f, std::sqrt(horizSq));
                        sim->state.collision.body.velocity.x += (-diff.x / dLen) * 5.5f;
                        sim->state.collision.body.velocity.z += (diff.z / dLen) * 5.5f;
                        sim->state.damage.ApplyZoneImpact(0, impactIntensity * 0.28f);
                        sim->state.damage.ApplyZoneImpact(1, impactIntensity * 0.28f);
                        rCar.SyncDamageDeformation();
                    }
                    if (rIdx == 0 && onPlayerImpact) {
                        onPlayerImpact(impactIntensity);
                    }
                    break;
                }
            }
        }
    }
} // namespace OpenNFS
