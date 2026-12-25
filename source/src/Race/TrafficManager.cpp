#include "TrafficManager.h"
#include "../Config.h"
#include "../Loaders/CarLoader.h"
#include "../Util/Logger.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/quaternion.hpp>
#include <limits>

namespace OpenNFS {
    namespace {
        struct Obb2D {
            glm::vec2 center{};
            glm::vec2 right{1.f, 0.f};
            glm::vec2 forward{0.f, 1.f};
            float halfW{0.88f};
            float halfL{2.20f};
            float centerY{0.f};
            float halfH{0.72f};
        };

        Obb2D BuildWorldObb2D(Car const &car, TrafficManager::LocalCarBox const &box) {
            glm::vec3 const &pos = car.carBodyModel.position;
            glm::quat const &q = car.carBodyModel.orientation;
            glm::vec3 const fwd3 = q * glm::vec3(0.f, 0.f, 1.f);
            glm::vec2 fwd(fwd3.x, fwd3.z);
            float const fLen = glm::length(fwd);
            fwd = (fLen > 1e-4f) ? (fwd / fLen) : glm::vec2(0.f, 1.f);
            glm::vec3 const right3 = q * glm::vec3(1.f, 0.f, 0.f);
            glm::vec2 right(right3.x, right3.z);
            // 与 fwd 严格正交化，保证 2D SAT 投影完全精准
            right -= fwd * glm::dot(right, fwd);
            float const rLen = glm::length(right);
            right = (rLen > 1e-4f) ? (right / rLen) : glm::vec2(fwd.y, -fwd.x);

            Obb2D o;
            o.right = right;
            o.forward = fwd;
            o.halfW = box.half.x;
            o.halfL = box.half.z;
            o.halfH = box.half.y;
            o.center = glm::vec2(pos.x, pos.z) + right * box.center.x + fwd * box.center.z;
            o.centerY = pos.y + box.center.y;
            return o;
        }

        // 标准 2D SAT（4 条分离轴）精确有向包围盒碰撞检测：返回穿透法线 normalOut（由 traffic 指向 racer）与最小穿透深度
        bool IntersectObb2D(Obb2D const &racer, Obb2D const &traffic, glm::vec2 &normalOut, float &penetrationOut) {
            if (std::fabs(racer.centerY - traffic.centerY) > (racer.halfH + traffic.halfH)) {
                return false;
            }
            glm::vec2 const d = racer.center - traffic.center;
            float const maxRadius = std::hypot(racer.halfW, racer.halfL) + std::hypot(traffic.halfW, traffic.halfL);
            if (glm::dot(d, d) > maxRadius * maxRadius) {
                return false;
            }

            std::array<glm::vec2, 4> const axes{racer.right, racer.forward, traffic.right, traffic.forward};
            float minOverlap = std::numeric_limits<float>::max();
            glm::vec2 bestAxis{1.f, 0.f};

            for (auto const &axis : axes) {
                float const projR = std::fabs(glm::dot(axis, racer.right)) * racer.halfW +
                                    std::fabs(glm::dot(axis, racer.forward)) * racer.halfL;
                float const projT = std::fabs(glm::dot(axis, traffic.right)) * traffic.halfW +
                                    std::fabs(glm::dot(axis, traffic.forward)) * traffic.halfL;
                float const dist = glm::dot(d, axis);
                float const overlap = (projR + projT) - std::fabs(dist);
                if (overlap <= 0.f) {
                    return false;
                }
                if (overlap < minOverlap) {
                    minOverlap = overlap;
                    bestAxis = (dist < 0.f) ? -axis : axis;
                }
            }

            normalOut = bestAxis;
            penetrationOut = minOverlap;
            return true;
        }
    } // namespace

    TrafficManager::LocalCarBox TrafficManager::ComputeCarLocalBox(Car const &car) {
        LocalCarBox box;
        auto const &verts = car.carBodyModel.m_vertices;
        if (!verts.empty()) {
            glm::vec3 lo(std::numeric_limits<float>::max());
            glm::vec3 hi(std::numeric_limits<float>::lowest());
            for (auto const &v : verts) {
                lo = glm::min(lo, v);
                hi = glm::max(hi, v);
            }
            glm::vec3 const c = (lo + hi) * 0.5f;
            glm::vec3 const h = (hi - lo) * 0.5f;
            // 轻微内收 5% 紧贴真实车壳轮廓（剔除后视镜/天线尖端虚胖），彻底消除隐形空气墙
            box.center = c;
            box.half = {
                std::clamp(h.x * 0.94f, 0.72f, 1.38f),
                std::clamp(h.y * 0.95f, 0.55f, 2.20f),
                std::clamp(h.z * 0.95f, 1.60f, 5.20f)
            };
        } else {
            auto const &ms = car.assetData.metadata.nfs3ModelHalfSize;
            if (ms.x > 0.3f && ms.z > 0.8f) {
                box.half = {
                    std::clamp(ms.x * 0.94f, 0.72f, 1.38f),
                    std::clamp(ms.y * 0.95f, 0.55f, 2.20f),
                    std::clamp(ms.z * 0.95f, 1.60f, 5.20f)
                };
            }
        }
        return box;
    }

    TrafficManager::LocalCarBox const &TrafficManager::GetCachedRacerBox(Car const &car) {
        auto it = m_racerBoxCache.find(&car);
        if (it != m_racerBoxCache.end()) return it->second;
        return m_racerBoxCache.emplace(&car, ComputeCarLocalBox(car)).first->second;
    }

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

        static constexpr std::array<char const *, 8> kTrafficPool{
            "traffic/sedan4", "traffic/suv", "traffic/pickup", "traffic/wagon",
            "traffic/hatchbk", "traffic/minivan", "traffic/sedan2", "traffic/bus"
        };

        constexpr std::array<double, 6> kSpawnOffsets{140.0, 260.0, 460.0, 720.0, 1020.0, 1380.0};
        constexpr std::array<bool, 6> kOncoming{true, false, true, false, true, false};
        constexpr std::array<float, 6> kBaseSpeeds{16.5f, 15.0f, 18.0f, 14.5f, 17.5f, 13.5f};

        for (std::size_t i = 0; i < kSpawnOffsets.size(); ++i) {
            std::shared_ptr<Car> car;
            char const *chosenId = "traffic";
            for (std::size_t attempt = 0; attempt < kTrafficPool.size(); ++attempt) {
                char const *id = kTrafficPool[(i + attempt) % kTrafficPool.size()];
                try {
                    car = CarLoader::LoadCar(NFSVersion::NFS_4, id);
                    if (car) { chosenId = id; break; }
                } catch (...) {}
            }
            if (!car) continue;

            car->vehicleState.headlightsActive = night || kOncoming[i];
            car->vehicleState.brakePedal = 0.f;
            TrafficUnit u;
            u.car = car;
            u.box = ComputeCarLocalBox(*car);
            u.distance = std::fmod(kSpawnOffsets[i], m_loopLength);
            u.oncoming = kOncoming[i];
            u.laneFraction = u.oncoming ? -0.46f : 0.46f;
            u.targetSpeedMps = kBaseSpeeds[i];
            u.speedMps = u.targetSpeedMps;
            _PoseUnit(u, 0.f);

            LOG(INFO) << "[TrafficManager] Unit " << i << " (" << chosenId << ") exact OBB half="
                      << u.box.half.x << "x" << u.box.half.y << "x" << u.box.half.z;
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

        glm::vec3 right = glm::cross(fwd, up);
        if (glm::length(right) < 1e-4f) right = glm::vec3(1, 0, 0);
        else right = glm::normalize(right);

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
        // 根据真实车型底盘高度贴合路面（杜绝大巴/轿车悬空或陷地）
        float const groundLift = std::clamp(u.box.half.y - u.box.center.y, 0.30f, 0.85f);
        glm::vec3 const pos = center + right * lateral + up * groundLift;
        u.velocityWorld = carFwd * u.speedMps;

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

            if (!allowCollision) continue;
            Obb2D const trafficObb = BuildWorldObb2D(*u.car, u.box);
            glm::vec2 const vT(u.velocityWorld.x, u.velocityWorld.z);

            for (std::size_t rIdx = 0; rIdx < racers.size(); ++rIdx) {
                auto &rCar = *racers[rIdx]->vehicle;
                Obb2D const racerObb = BuildWorldObb2D(rCar, GetCachedRacerBox(rCar));

                glm::vec2 normalXZ{};
                float penetration = 0.f;
                if (!IntersectObb2D(racerObb, trafficObb, normalXZ, penetration)) {
                    continue;
                }

                // 1. 无论是否处于伤害冷却，立即沿精确 MTV 法线推离，彻底杜绝穿模穿过 NPC 车体！
                float const sepDist = std::min(penetration + 0.035f, 1.25f);
                glm::vec2 const pushXZ = normalXZ * sepDist;
                float closingSpeed = 0.f;

                if (auto *sim = rCar.GetNFS4Simulation()) {
                    // 注意 NFS4 物理坐标与 OpenGL 渲染坐标 X 轴反向 (nfs4.x = -gl.x, nfs4.z = gl.z)
                    sim->state.collision.body.position.x -= pushXZ.x;
                    sim->state.collision.body.position.z += pushXZ.y;

                    glm::vec2 const vR(-sim->state.collision.body.velocity.x, sim->state.collision.body.velocity.z);
                    glm::vec2 const relV = vR - vT;
                    float const vn = glm::dot(relV, normalXZ);
                    closingSpeed = std::max(0.f, -vn);
                    if (vn < 0.f) {
                        // 法向真实弹性反弹 + 轻微切向擦碰阻尼（侧面擦肩顺滑保留前向速度，正面撞击真实减速反弹）
                        constexpr float kRestitution = 0.28f;
                        glm::vec2 const tangentXZ(-normalXZ.y, normalXZ.x);
                        float const vt = glm::dot(relV, tangentXZ);
                        glm::vec2 const vNew = vR + normalXZ * (-(1.f + kRestitution) * vn) - tangentXZ * (vt * 0.08f);
                        sim->state.collision.body.velocity.x = -vNew.x;
                        sim->state.collision.body.velocity.z =  vNew.y;
                        sim->state.handling.input.velocity.x = -vNew.x;
                        sim->state.handling.input.velocity.z =  vNew.y;
                    }
                } else if (auto *body = rCar.GetVehicleRigidBody()) {
                    btTransform tf = body->getWorldTransform();
                    btVector3 org = tf.getOrigin();
                    org.setX(org.x() + pushXZ.x);
                    org.setZ(org.z() + pushXZ.y);
                    tf.setOrigin(org);
                    body->setWorldTransform(tf);
                    btVector3 lv = body->getLinearVelocity();
                    glm::vec2 const vR(lv.x(), lv.z());
                    float const vn = glm::dot(vR - vT, normalXZ);
                    closingSpeed = std::max(0.f, -vn);
                    if (vn < 0.f) {
                        glm::vec2 const vNew = vR + normalXZ * (-1.28f * vn);
                        body->setLinearVelocity({vNew.x, lv.y(), vNew.y});
                    }
                }

                // 2. 伤害、NPC 偏转与撞击音效受冷却节流，且严格按真实法向撞击速度缩放强度
                if (u.hitCooldown <= 0.f && closingSpeed > 1.2f) {
                    u.hitCooldown = 0.45f;
                    u.stunTimer = std::clamp(closingSpeed * 0.10f, 0.8f, 2.4f);
                    float const sideSign = (glm::dot(normalXZ, trafficObb.right) >= 0.f) ? -1.f : 1.f;
                    u.spinAngle = sideSign * std::clamp(closingSpeed * 0.014f, 0.08f, 0.32f);
                    float const impactIntensity = std::clamp(closingSpeed / 38.f, 0.15f, 1.0f);

                    if (auto *sim = rCar.GetNFS4Simulation(); sim && Config::get().race.damageEnabled) {
                        // 区分正面撞击与侧面擦蹭，精准分配到对应车损区
                        float const frontAlign = std::fabs(glm::dot(normalXZ, racerObb.forward));
                        if (frontAlign > 0.55f) {
                            sim->state.damage.ApplyZoneImpact(0, impactIntensity * 0.30f);
                            sim->state.damage.ApplyZoneImpact(1, impactIntensity * 0.30f);
                        } else {
                            int const sideZone = (glm::dot(normalXZ, racerObb.right) >= 0.f) ? 2 : 3;
                            sim->state.damage.ApplyZoneImpact(sideZone, impactIntensity * 0.22f);
                        }
                        rCar.SyncDamageDeformation();
                    }
                    if (rIdx == 0 && onPlayerImpact) {
                        onPlayerImpact(impactIntensity);
                    }
                }
            }
        }
    }
} // namespace OpenNFS
