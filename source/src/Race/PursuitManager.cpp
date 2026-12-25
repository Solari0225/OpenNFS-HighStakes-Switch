#include "PursuitManager.h"

#include "../Config.h"
#include "../Loaders/CarLoader.h"
#include "../Physics/Car.h"
#include "../Util/Logger.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <glm/gtc/quaternion.hpp>
#include <limits>

namespace OpenNFS {
    namespace {
        struct LocalBox {
            glm::vec3 center{0.f};
            glm::vec3 half{0.88f, 0.68f, 2.20f};
        };

        struct Obb2D {
            glm::vec2 center{};
            glm::vec2 right{1.f, 0.f};
            glm::vec2 forward{0.f, 1.f};
            float halfW{0.88f};
            float halfL{2.20f};
            float centerY{0.f};
            float halfH{0.68f};
        };

        LocalBox ComputeLocalBox(Car const &car) {
            LocalBox box;
            auto const &verts = car.carBodyModel.m_vertices;
            if (!verts.empty()) {
                glm::vec3 lo(std::numeric_limits<float>::max());
                glm::vec3 hi(std::numeric_limits<float>::lowest());
                for (auto const &v : verts) {
                    lo = glm::min(lo, v);
                    hi = glm::max(hi, v);
                }
                box.center = (lo + hi) * 0.5f;
                glm::vec3 const h = (hi - lo) * 0.5f;
                box.half = {
                    std::clamp(h.x * 0.94f, 0.72f, 1.38f),
                    std::clamp(h.y * 0.95f, 0.55f, 2.20f),
                    std::clamp(h.z * 0.95f, 1.60f, 5.20f)
                };
            }
            return box;
        }

        Obb2D BuildWorldObb2D(Car const &car, LocalBox const &box) {
            glm::vec3 const &pos = car.carBodyModel.position;
            glm::quat const &q = car.carBodyModel.orientation;
            glm::vec3 const fwd3 = q * glm::vec3(0.f, 0.f, 1.f);
            glm::vec2 fwd(fwd3.x, fwd3.z);
            float const fLen = glm::length(fwd);
            fwd = (fLen > 1e-4f) ? (fwd / fLen) : glm::vec2(0.f, 1.f);
            glm::vec3 const right3 = q * glm::vec3(1.f, 0.f, 0.f);
            glm::vec2 right(right3.x, right3.z);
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

        bool IntersectObb2D(Obb2D const &a, Obb2D const &b, glm::vec2 &normalOut, float &penOut) {
            if (std::fabs(a.centerY - b.centerY) > (a.halfH + b.halfH)) return false;
            glm::vec2 const d = a.center - b.center;
            float const maxR = std::hypot(a.halfW, a.halfL) + std::hypot(b.halfW, b.halfL);
            if (glm::dot(d, d) > maxR * maxR) return false;

            std::array<glm::vec2, 4> const axes{a.right, a.forward, b.right, b.forward};
            float minOverlap = std::numeric_limits<float>::max();
            glm::vec2 bestAxis{1.f, 0.f};
            for (auto const &axis : axes) {
                float const projA = std::fabs(glm::dot(axis, a.right)) * a.halfW +
                                    std::fabs(glm::dot(axis, a.forward)) * a.halfL;
                float const projB = std::fabs(glm::dot(axis, b.right)) * b.halfW +
                                    std::fabs(glm::dot(axis, b.forward)) * b.halfL;
                float const dist = glm::dot(d, axis);
                float const overlap = (projA + projB) - std::fabs(dist);
                if (overlap <= 0.f) return false;
                if (overlap < minOverlap) {
                    minOverlap = overlap;
                    bestAxis = (dist < 0.f) ? -axis : axis;
                }
            }
            normalOut = bestAxis;
            penOut = minOverlap;
            return true;
        }
    } // namespace
    PursuitManager::PursuitManager(std::shared_ptr<Track> const &track,
                                   std::vector<std::shared_ptr<CarAgent>> const &racers,
                                   std::vector<std::size_t> policeIndices,
                                   bool const enabled,
                                   bool const beTheCop)
        : m_track(track), m_racers(racers) {
        m_state.beTheCop = beTheCop;
        m_state.active = enabled && !racers.empty() && (beTheCop || !policeIndices.empty());
        if (!m_state.active) return;

        auto const &vroad = m_track->Assets().virtualRoad;
        if (vroad.size() >= 2) {
            double total = 0.0;
            for (std::size_t i = 0; i < vroad.size(); ++i) {
                total += glm::distance(vroad[i].position, vroad[(i + 1) % vroad.size()].position);
            }
            m_avgRowLength = static_cast<float>(std::max(1.5, total / static_cast<double>(vroad.size())));
        }

        _LoadSupportModels();

        if (beTheCop) {
            m_racers[0]->vehicle->vehicleState.isPolice = true;
            m_racers[0]->vehicle->vehicleState.sirenActive = true;
            m_racers[0]->vehicle->vehicleState.headlightsActive = true;
            m_state.playerSirenOn = true;
            m_state.inPursuit = true;
            m_state.patrolTimeLeft = 180.f;
            for (std::size_t i = 1; i < m_racers.size(); ++i) {
                m_speeders.push_back({i, false, 0.f});
            }
            m_state.totalSpeeders = static_cast<int>(m_speeders.size());
            _TriggerBanner("BE THE COP! INTERCEPT & ARREST ALL SPEEDERS!", 6.5f, true);
            if (Config::get().race.forceChopperDemo) {
                m_state.chopperActive = true;
                m_chopperTimer = 90.f;
            }
            if (Config::get().race.forceRoadblockDemo && !vroad.empty()) {
                _SpawnHazard(m_racers[0]->RoadRow(), PursuitHazardKind::Roadblock, 9);
            }
            _RebuildExtraRenderList();
            LOG(INFO) << "[PursuitManager] Activated BE THE COP with " << m_speeders.size() << " speeder targets";
            return;
        }

        for (auto const idx : policeIndices) {
            if (idx > 0 && idx < m_racers.size()) {
                m_cops.push_back({idx, true, 0.f});
                m_racers[idx]->vehicle->vehicleState.isPolice = true;
                m_racers[idx]->vehicle->vehicleState.sirenActive = true;
            }
        }
        m_state.inPursuit = true;
        m_state.heatLevel = Config::get().race.forceRoadblockDemo ? 3 : 1;
        m_state.maxHeatLevel = m_state.heatLevel;
        m_state.activeCopCount = static_cast<int>(m_cops.size());
        _TriggerBanner("HOT PURSUIT! EVADE PATROL UNITS", 6.5f, true);

        if (Config::get().race.forceChopperDemo || Config::get().race.forceRoadblockDemo) {
            m_state.chopperActive = true;
            m_chopperTimer = 90.f;
        }
        if (Config::get().race.forceRoadblockDemo && !vroad.empty()) {
            _SpawnHazard(m_racers[0]->RoadRow(), PursuitHazardKind::SpikeStrip, 7);
        }
        _RebuildExtraRenderList();
        LOG(INFO) << "[PursuitManager] Activated Hot Pursuit with " << m_cops.size() << " police units";
    }

    void PursuitManager::_LoadSupportModels() {
        if (!m_track || m_track->Assets().nfsVersion != NFSVersion::NFS_4) return;
        // 1. 加载 2 辆真 3D 原版路障警车（traffic/pursuit/caprice，失败则回退 pcor）
        for (int i = 0; i < 2; ++i) {
            for (char const *id : {"traffic/pursuit/caprice", "traffic/pursuit/sedan", "pcor"}) {
                try {
                    auto car = CarLoader::LoadCar(NFSVersion::NFS_4, id);
                    if (car) {
                        car->vehicleState.isPolice = true;
                        car->vehicleState.sirenActive = true;
                        car->vehicleState.headlightsActive = true;
                        car->vehicleState.brakePedal = 1.0f;
                        m_roadblockCars[i] = std::move(car);
                        break;
                    }
                } catch (...) {}
            }
        }
        // 2. 加载原版 3D 警用直升机（traffic/choppers/0000: hel.fce + hel00.tga）
        try {
            m_chopperCar = CarLoader::LoadCar(NFSVersion::NFS_4, "traffic/choppers/0000");
            if (m_chopperCar) {
                m_chopperCar->vehicleState.isPolice = true;
                m_chopperCar->vehicleState.sirenActive = true;
                m_chopperCar->vehicleState.headlightsActive = true;
                LOG(INFO) << "[PursuitManager] Loaded original 3D police helicopter (hel.fce)";
            }
        } catch (std::exception const &error) {
            LOG(WARNING) << "[PursuitManager] Helicopter model unavailable: " << error.what();
        }
    }

    void PursuitManager::_RebuildExtraRenderList() {
        m_extraRenderCars.clear();
        if (m_state.hazardKind != PursuitHazardKind::None) {
            for (auto const &c : m_roadblockCars) {
                if (c) m_extraRenderCars.push_back(c);
            }
        }
        if (m_state.chopperActive && m_chopperCar) {
            m_extraRenderCars.push_back(m_chopperCar);
        }
    }

    void PursuitManager::_TriggerBanner(std::string text, float const duration, bool const urgent) {
        m_state.bannerText = std::move(text);
        m_state.bannerTimer = duration;
        m_state.bannerUrgent = urgent;
    }

    float PursuitManager::_SignedRowDeltaMetres(unsigned const fromRow, unsigned const toRow) const {
        auto const n = static_cast<int>(m_track->Assets().virtualRoad.size());
        if (n <= 0) return 0.f;
        int diff = static_cast<int>(toRow) - static_cast<int>(fromRow);
        if (diff > n / 2) diff -= n;
        if (diff < -n / 2) diff += n;
        return static_cast<float>(diff) * m_avgRowLength;
    }

    void PursuitManager::_RedeployCopAhead(CopUnit &cop, unsigned const playerRow, int const rowsAhead) {
        auto const &vroad = m_track->Assets().virtualRoad;
        if (vroad.empty() || cop.racerIndex >= m_racers.size()) return;
        std::size_t const n = vroad.size();
        unsigned const targetRow = static_cast<unsigned>((static_cast<int>(playerRow) + rowsAhead + static_cast<int>(n)) % static_cast<int>(n));
        auto const &vr = vroad[targetRow];
        glm::vec3 const fwd = glm::length(vr.forward) > 1e-4f ? glm::normalize(vr.forward) : glm::vec3(0, 0, 1);
        glm::vec3 const up = glm::length(vr.normal) > 1e-4f ? glm::normalize(vr.normal) : glm::vec3(0, 1, 0);
        glm::vec3 const right = glm::normalize(glm::cross(up, fwd));
        float const sideOffset = ((cop.racerIndex & 1) ? 2.2f : -2.2f);
        glm::vec3 const pos = vr.position + right * sideOffset + up * 0.25f;
        glm::mat3 basis(right, up, fwd);
        glm::quat const orient = glm::quat_cast(basis);
        m_racers[cop.racerIndex]->PlaceOnRoad(pos, orient, targetRow);
        cop.redeployCooldown = 12.f;
    }

    void PursuitManager::_PoseRoadblockCars(float const deltaTime) {
        if (m_state.hazardKind == PursuitHazardKind::None) return;
        glm::vec3 const &fwd = m_state.hazardFwdDir;
        glm::vec3 const &up = m_state.hazardUpDir;
        glm::vec3 const &right = m_state.hazardRightDir;

        // 右手正交基用于构建无反射畸变的车身朝向四元数（col0 × col1 = col2 => col0 = cross(up, fwd)）
        glm::vec3 const carBasisRight = glm::normalize(glm::cross(up, fwd));
        glm::mat3 const baseMat(carBasisRight, up, fwd);
        glm::quat const baseOrient = glm::quat_cast(baseMat);

        // 钉刺带模式下警车退守在钉刺带后方 3.4m 处警戒，彻底不遮挡前方地面钉刺带与缺口分界线；
        // 纯路障模式下 2 辆警车直接横斜封锁 [spikeLatMin, spikeLatMax] 区间，留出清晰安全缺口
        float const longOffset = (m_state.hazardKind == PursuitHazardKind::SpikeStrip) ? 3.4f : 0.f;
        float const span = std::max(0.5f, m_state.spikeLatMax - m_state.spikeLatMin);
        float const margin = std::min(0.45f, span * 0.12f);
        float const latA = m_state.spikeLatMin + margin;
        float const latB = m_state.spikeLatMax - margin;

        for (int i = 0; i < 2; ++i) {
            auto &car = m_roadblockCars[i];
            if (!car) continue;
            float const frac = (i == 0) ? 0.25f : 0.78f;
            float const lat = glm::mix(latA, latB, frac);
            LocalBox const box = ComputeLocalBox(*car);
            float const groundLift = std::clamp(box.half.y - box.center.y, 0.34f, 0.78f);
            glm::vec3 const pos = m_state.hazardCenterWorld + right * lat + fwd * longOffset + up * groundLift;

            // 斜摆约 70° 面向来车形成经典 EA 警车斜阵路障
            float const yaw = (m_state.hazardGapLeft ? 1.20f : -1.20f) + (i == 0 ? -0.14f : 0.14f);
            glm::quat const orient = glm::angleAxis(yaw, up) * baseOrient;
            btTransform tf;
            tf.setOrigin(btVector3(pos.x, pos.y, pos.z));
            tf.setRotation(btQuaternion(orient.x, orient.y, orient.z, orient.w));
            car->UpdateMeshesToTransform(tf, true);
            car->vehicleState.sirenActive = true;
            car->vehicleState.sirenPhase = std::fmod(car->vehicleState.sirenPhase + deltaTime + i * 0.3f, 10.f);
        }
    }

    void PursuitManager::_SpawnHazard(unsigned const anchorRow, PursuitHazardKind const kind, int const rowsAheadOverride) {
        auto const &vroad = m_track->Assets().virtualRoad;
        if (vroad.size() < 16) return;
        int const rowsAhead = rowsAheadOverride > 0
            ? rowsAheadOverride
            : std::max(16, static_cast<int>(155.f / std::max(m_avgRowLength, 2.f)));
        std::size_t const n = vroad.size();
        bool const reversed = Config::get().race.reverseTrack;
        int const signedStep = reversed ? -rowsAhead : rowsAhead;
        m_hazardRow = static_cast<unsigned>((static_cast<int>(anchorRow) + signedStep + static_cast<int>(n) * 4) % static_cast<int>(n));
        m_hazardTriggered = false;
        m_prevHazardLongInit = false;
        m_prevHazardLongDist = 0.f;
        m_roadblockHitCooldown = 0.f;
        m_state.hazardKind = kind;
        m_rng = m_rng * 1664525u + 1013904223u;
        m_state.hazardGapLeft = ((m_rng >> 16) & 1u) != 0u;

        auto const &vr = vroad[m_hazardRow];
        glm::vec3 const up = glm::length(vr.normal) > 1e-4f ? glm::normalize(vr.normal) : glm::vec3(0, 1, 0);
        glm::vec3 rawFwd = glm::length(vr.forward) > 1e-4f ? glm::normalize(vr.forward) : glm::vec3(0, 0, 1);
        if (reversed) rawFwd = -rawFwd;
        // 用真实相邻 vroad 位置差分强校验前进方向符号，彻底杜绝任意赛道局部 forward 反向导致钉刺带隐身或错位
        std::size_t const nextRow = static_cast<std::size_t>((static_cast<int>(m_hazardRow) + (reversed ? -1 : 1) + static_cast<int>(n)) % static_cast<int>(n));
        glm::vec3 const segDir = vroad[nextRow].position - vr.position;
        if (glm::length(segDir) > 0.05f && glm::dot(rawFwd, segDir) < 0.f) {
            rawFwd = -rawFwd;
        }
        glm::vec3 fwd = rawFwd - up * glm::dot(rawFwd, up);
        fwd = glm::length(fwd) > 1e-4f ? glm::normalize(fwd) : glm::vec3(0, 0, 1);
        // OpenGL 相机视角下：面向 fwd、头顶 up 时，cross(fwd, up) 严格指向驾驶员正右侧
        glm::vec3 const right = glm::normalize(glm::cross(fwd, up));

        // 依据赛道真实左右护墙宽度划分「安全缺口」与「钉刺带/警车封堵区」（唯一真值，渲染与判定 100% 统一）
        float const rawLeft = reversed ? glm::length(vr.rightWall) : glm::length(vr.leftWall);
        float const rawRight = reversed ? glm::length(vr.leftWall) : glm::length(vr.rightWall);
        float const leftHalfW = std::clamp(rawLeft * 0.85f, 3.6f, 5.8f);
        float const rightHalfW = std::clamp(rawRight * 0.85f, 3.6f, 5.8f);
        float const totalW = leftHalfW + rightHalfW;
        // 留出宽裕且清晰的通行缺口（占路宽 44%，3.3m~4.5m，宽于任意超跑）
        float const gapW = std::clamp(totalW * 0.44f, 3.3f, 4.5f);

        float gapLatMin = 0.f, gapLatMax = 0.f;
        float spikeLatMin = 0.f, spikeLatMax = 0.f;
        if (m_state.hazardGapLeft) {
            gapLatMin = -leftHalfW;
            gapLatMax = -leftHalfW + gapW;
            spikeLatMin = gapLatMax;
            spikeLatMax = rightHalfW;
        } else {
            spikeLatMin = -leftHalfW;
            spikeLatMax = rightHalfW - gapW;
            gapLatMin = spikeLatMax;
            gapLatMax = rightHalfW;
        }

        // NFS4Loader 已对 vr.position.y 抬升 0.20m，此处微降 0.14m 使钉刺带紧贴真实路面不悬空
        glm::vec3 const groundCenter = vr.position - up * 0.14f;
        m_state.hazardCenterWorld = groundCenter;
        m_state.hazardFwdDir = fwd;
        m_state.hazardRightDir = right;
        m_state.hazardUpDir = up;
        m_state.hazardLeftWorld = groundCenter - right * leftHalfW;
        m_state.hazardRightWorld = groundCenter + right * rightHalfW;
        m_state.spikeStartWorld = groundCenter + right * spikeLatMin;
        m_state.spikeEndWorld = groundCenter + right * spikeLatMax;
        m_state.gapStartWorld = groundCenter + right * gapLatMin;
        m_state.gapEndWorld = groundCenter + right * gapLatMax;
        m_state.hazardGapCenterWorld = groundCenter + right * ((gapLatMin + gapLatMax) * 0.5f);
        m_state.spikeLatMin = spikeLatMin;
        m_state.spikeLatMax = spikeLatMax;
        m_state.gapLatMin = gapLatMin;
        m_state.gapLatMax = gapLatMax;

        _PoseRoadblockCars(0.f);
        _RebuildExtraRenderList();

        bool const visualGapLeft = Config::get().race.mirroredTrack ? !m_state.hazardGapLeft : m_state.hazardGapLeft;
        if (m_state.beTheCop) {
            _TriggerBanner(kind == PursuitHazardKind::SpikeStrip
                               ? "DISPATCH: SPIKE STRIP ROADBLOCK DEPLOYED AHEAD!"
                               : "DISPATCH: 3D POLICE ROADBLOCK DEPLOYED AHEAD!", 3.2f, true);
        } else if (kind == PursuitHazardKind::SpikeStrip) {
            _TriggerBanner(visualGapLeft ? "SPIKE STRIP ROADBLOCK AHEAD - PASS LEFT!"
                                         : "SPIKE STRIP ROADBLOCK AHEAD - PASS RIGHT!", 3.2f, true);
        } else {
            _TriggerBanner(visualGapLeft ? "3D ROADBLOCK AHEAD - PASS LEFT!"
                                         : "3D ROADBLOCK AHEAD - PASS RIGHT!", 3.2f, true);
        }
    }

    void PursuitManager::_UpdateChopper(float const deltaTime, glm::vec3 const &targetPos, glm::vec3 const &targetForward) {
        if (!m_state.chopperActive || !m_chopperCar) return;
        m_chopperTimer = std::max(0.f, m_chopperTimer - deltaTime);
        if (m_chopperTimer <= 0.f && !Config::get().race.forceChopperDemo && !Config::get().race.forceRoadblockDemo) {
            m_state.chopperActive = false;
            _RebuildExtraRenderList();
            return;
        }
        m_chopperOrbitAngle += deltaTime * 0.95f;
        glm::vec3 const fwd = glm::length(targetForward) > 1e-4f ? glm::normalize(targetForward) : glm::vec3(0, 0, 1);
        glm::vec3 const up(0.f, 1.f, 0.f);
        glm::vec3 const right = glm::normalize(glm::cross(up, fwd));

        // 空中追光航迹：在目标前方 24~30m、上方 6.5~8.0m 处呈 S 型盘旋锁定，确保驾驶视角正中清晰可见
        glm::vec3 const desiredPos = targetPos + fwd * (26.f + std::sin(m_chopperOrbitAngle * 0.7f) * 4.f)
                                   + right * (std::cos(m_chopperOrbitAngle) * 6.5f)
                                   + up * (6.8f + std::sin(m_chopperOrbitAngle * 1.3f) * 1.0f);
        if (!m_chopperPosInit) {
            m_chopperPos = desiredPos;
            m_chopperPosInit = true;
        } else {
            m_chopperPos += (desiredPos - m_chopperPos) * std::min(1.f, deltaTime * 3.8f);
        }

        // 机头朝向目标并带真实飞行俯仰与侧倾
        glm::vec3 lookDir = targetPos - m_chopperPos;
        lookDir.y *= 0.25f;
        if (glm::length(lookDir) < 1e-3f) lookDir = fwd;
        else lookDir = glm::normalize(lookDir);
        glm::vec3 const cRight = glm::normalize(glm::cross(up, lookDir));
        glm::vec3 const cUp = glm::normalize(glm::cross(lookDir, cRight));
        glm::quat const orient = glm::quat_cast(glm::mat3(cRight, cUp, lookDir)) *
                                 glm::angleAxis(std::sin(m_chopperOrbitAngle) * 0.22f, glm::vec3(0, 0, 1));

        btTransform tf;
        tf.setOrigin(btVector3(m_chopperPos.x, m_chopperPos.y, m_chopperPos.z));
        tf.setRotation(btQuaternion(orient.x, orient.y, orient.z, orient.w));
        m_chopperCar->UpdateMeshesToTransform(tf, true);
        m_chopperCar->vehicleState.sirenPhase = std::fmod(m_chopperCar->vehicleState.sirenPhase + deltaTime * 1.6f, 10.f);

        m_state.chopperWorldPos = m_chopperPos;
        m_state.chopperGroundPos = targetPos + glm::vec3(0, 0.25f, 0);
    }

    void PursuitManager::TogglePlayerSiren() {
        if (!m_state.active || !m_state.beTheCop || m_racers.empty()) return;
        m_state.playerSirenOn = !m_state.playerSirenOn;
        m_racers[0]->vehicle->vehicleState.sirenActive = m_state.playerSirenOn;
        _TriggerBanner(m_state.playerSirenOn ? "POLICE SIREN & LIGHTBAR: ON" : "POLICE SIREN & LIGHTBAR: OFF", 1.8f, false);
    }

    void PursuitManager::RequestCopRoadblock(bool const spikeStrip) {
        if (!m_state.active || !m_state.beTheCop || m_state.roadblockCooldown > 0.f || m_racers.empty()) return;
        unsigned anchorRow = m_racers[0]->RoadRow();
        // 优先部署在当前锁定飙车族正前方 130m 处拦截！
        float bestDist = 9999.f;
        for (auto const &sp : m_speeders) {
            if (sp.arrested) continue;
            float const d = glm::distance(m_racers[0]->vehicle->carBodyModel.position,
                                          m_racers[sp.racerIndex]->vehicle->carBodyModel.position);
            if (d < bestDist) {
                bestDist = d;
                anchorRow = m_racers[sp.racerIndex]->RoadRow();
            }
        }
        _SpawnHazard(anchorRow, spikeStrip ? PursuitHazardKind::SpikeStrip : PursuitHazardKind::Roadblock);
        m_state.roadblockCooldown = 16.f;
    }

    void PursuitManager::RequestCopChopper() {
        if (!m_state.active || !m_state.beTheCop || m_state.chopperCooldown > 0.f || !m_chopperCar) return;
        m_state.chopperActive = true;
        m_chopperTimer = 28.f;
        m_state.chopperCooldown = 32.f;
        _RebuildExtraRenderList();
        _TriggerBanner("CHOPPER 1 AIRBORNE - TRACKING SPEEDER!", 3.2f, true);
    }

    void PursuitManager::_UpdateHazard(float const deltaTime, unsigned const playerRow) {
        if (m_state.hazardKind == PursuitHazardKind::None) {
            if (!m_state.beTheCop && m_state.inPursuit && m_state.heatLevel >= 2 &&
                m_racers.front()->vehicle->GetSpeedKmHour() > 65.f) {
                m_hazardCooldown -= deltaTime;
                if (m_hazardCooldown <= 0.f) {
                    PursuitHazardKind const kind = (m_state.heatLevel >= 3) ? PursuitHazardKind::SpikeStrip : PursuitHazardKind::Roadblock;
                    _SpawnHazard(playerRow, kind);
                    m_hazardCooldown = (m_state.heatLevel >= 3) ? 18.f : 24.f;
                }
            }
            return;
        }

        _PoseRoadblockCars(deltaTime);
        if (m_roadblockHitCooldown > 0.f) {
            m_roadblockHitCooldown = std::max(0.f, m_roadblockHitCooldown - deltaTime);
        }
        bool const reversed = Config::get().race.reverseTrack;
        float const rowDist = (reversed ? -1.f : 1.f) * _SignedRowDeltaMetres(playerRow, m_hazardRow);

        auto &playerCar = *m_racers.front()->vehicle;
        glm::vec3 const playerPos = playerCar.carBodyModel.position;
        glm::vec3 const rel = playerPos - m_state.hazardCenterWorld;
        // 精确 3D 纵向投影距离：到达前 longDist < 0，跨线瞬间 longDist == 0，越过后 longDist > 0
        float const longDist = glm::dot(rel, m_state.hazardFwdDir);
        float const latPos = glm::dot(rel, m_state.hazardRightDir);
        // 当玩家在 45m 以内时用真实 3D 纵向距离，远距（弯道/发夹弯）沿轨道里程显示
        float const dist = (std::fabs(rowDist) < 48.f) ? -longDist : rowDist;
        m_state.hazardDist = dist;

        if (m_state.beTheCop) {
            // 扮演警察模式下：路障真实拦截超速飙车族，使其减速/爆胎便于玩家抓捕！
            for (auto &sp : m_speeders) {
                if (sp.arrested) continue;
                auto &sCar = *m_racers[sp.racerIndex]->vehicle;
                glm::vec3 const sRel = sCar.carBodyModel.position - m_state.hazardCenterWorld;
                float const sLong = glm::dot(sRel, m_state.hazardFwdDir);
                float const sLat = glm::dot(sRel, m_state.hazardRightDir);
                if (std::fabs(sLong) < 2.2f && sLat >= m_state.spikeLatMin - 0.8f && sLat <= m_state.spikeLatMax + 0.8f) {
                    if (auto *sim = sCar.GetNFS4Simulation()) {
                        sim->state.collision.body.velocity.x *= 0.25f;
                        sim->state.collision.body.velocity.z *= 0.25f;
                        if (Config::get().race.damageEnabled) {
                            sim->state.damage.ApplyZoneImpact(0, 0.35f);
                            sCar.SyncDamageDeformation();
                        }
                    }
                    _TriggerBanner("SPEEDER HIT ROADBLOCK! MOVE IN TO ARREST!", 3.0f, true);
                    m_hazardTriggered = true;
                }
            }
            if ((rowDist < -45.f && m_hazardTriggered) || rowDist < -180.f || rowDist > 480.f) {
                m_state.hazardKind = PursuitHazardKind::None;
                m_state.hazardDist = 999.f;
                _RebuildExtraRenderList();
            }
            return;
        }

        // 1. 路障 3D 警车实体 2D SAT 精确 OBB 碰撞（所见即所得，撞警车反弹车损，走缺口零空气墙）
        if (std::fabs(rowDist) < 28.f && std::fabs(longDist) < 12.f) {
            LocalBox const pBox = ComputeLocalBox(playerCar);
            Obb2D const playerObb = BuildWorldObb2D(playerCar, pBox);
            for (auto const &rbCar : m_roadblockCars) {
                if (!rbCar) continue;
                Obb2D const copObb = BuildWorldObb2D(*rbCar, ComputeLocalBox(*rbCar));
                glm::vec2 normalXZ{};
                float pen = 0.f;
                if (!IntersectObb2D(playerObb, copObb, normalXZ, pen)) continue;

                float const sepDist = std::min(pen + 0.04f, 1.35f);
                glm::vec2 const pushXZ = normalXZ * sepDist;
                if (auto *sim = playerCar.GetNFS4Simulation()) {
                    sim->state.collision.body.position.x -= pushXZ.x;
                    sim->state.collision.body.position.z += pushXZ.y;
                    glm::vec2 const vR(-sim->state.collision.body.velocity.x, sim->state.collision.body.velocity.z);
                    float const vn = glm::dot(vR, normalXZ);
                    if (vn < 0.f) {
                        glm::vec2 const vNew = vR + normalXZ * (-1.32f * vn);
                        sim->state.collision.body.velocity.x = -vNew.x;
                        sim->state.collision.body.velocity.z =  vNew.y;
                        sim->state.handling.input.velocity.x = -vNew.x;
                        sim->state.handling.input.velocity.z =  vNew.y;
                    }
                    if (m_roadblockHitCooldown <= 0.f) {
                        m_roadblockHitCooldown = 0.75f;
                        m_hazardTriggered = true;
                        if (Config::get().race.damageEnabled) {
                            sim->state.damage.ApplyZoneImpact(0, 0.42f);
                            sim->state.damage.ApplyZoneImpact(1, 0.42f);
                            sim->state.damage.engine = std::clamp(sim->state.damage.engine + 0.18f, 0.f, 1.f);
                            playerCar.SyncDamageDeformation();
                        }
                        _TriggerBanner("ROADBLOCK IMPACT!", 2.5f, true);
                    }
                }
            }
        }

        // 2. 钉刺带精确过线横向区间判定（彻底消除 5.5m 提前误判与走缺口被扎胎！）
        if (std::fabs(rowDist) < 30.f) {
            bool const crossedPlane = m_prevHazardLongInit && (m_prevHazardLongDist < 0.f && longDist >= 0.f);
            bool const onStripBand = (std::fabs(longDist) <= 0.68f);
            if (!m_hazardTriggered) {
                if (m_state.hazardKind == PursuitHazardKind::SpikeStrip && (crossedPlane || onStripBand)) {
                    // 玩家车轮有效半宽 0.56m（真实轮距约 0.72m，留出 0.16m 边界友好容差）：
                    // 仅当车轮区间真实压上 [spikeLatMin, spikeLatMax] 才扎胎，走安全缺口 100% 绝不误刺！
                    constexpr float kTireHalfW = 0.56f;
                    bool const hitSpike = (latPos + kTireHalfW > m_state.spikeLatMin) &&
                                          (latPos - kTireHalfW < m_state.spikeLatMax);
                    if (hitSpike) {
                        m_hazardTriggered = true;
                        if (auto *sim = playerCar.GetNFS4Simulation()) {
                            if (Config::get().race.damageEnabled) {
                                sim->state.damage.wheels.fill(0.95f);
                                sim->state.damage.suspension.fill(std::max(sim->state.damage.suspension[0], 0.45f));
                                sim->state.damage.ApplyZoneImpact(0, 0.28f);
                                sim->state.damage.ApplyZoneImpact(1, 0.28f);
                                playerCar.SyncDamageDeformation();
                            }
                            sim->state.collision.body.velocity.x *= 0.44f;
                            sim->state.collision.body.velocity.z *= 0.44f;
                        }
                        m_state.spikeHit = true;
                        _TriggerBanner("TIRES BLOWN BY SPIKE STRIP!", 3.2f, true);
                        LOG(INFO) << "[Pursuit] SpikeStrip HIT long=" << longDist << " lat=" << latPos
                                  << " spike=[" << m_state.spikeLatMin << "," << m_state.spikeLatMax << "]";
                    } else if (crossedPlane || longDist >= 0.45f) {
                        m_hazardTriggered = true;
                        _TriggerBanner("SPIKE STRIP EVADED!", 2.2f, false);
                        LOG(INFO) << "[Pursuit] SpikeStrip EVADED long=" << longDist << " lat=" << latPos
                                  << " gap=[" << m_state.gapLatMin << "," << m_state.gapLatMax << "]";
                    }
                } else if (m_state.hazardKind == PursuitHazardKind::Roadblock && longDist > 4.2f) {
                    m_hazardTriggered = true;
                    _TriggerBanner("ROADBLOCK CLEARED!", 2.2f, false);
                }
            }
            m_prevHazardLongDist = longDist;
            m_prevHazardLongInit = true;
        }

        if (rowDist < -38.f || rowDist > 380.f) {
            m_state.hazardKind = PursuitHazardKind::None;
            m_state.hazardDist = 999.f;
            m_prevHazardLongInit = false;
            _RebuildExtraRenderList();
        }
    }

    NFS4::AIRaceSimulation::DecisionPolicy PursuitManager::BuildDecisionPolicy() {
        return [this](NFS4::RoadScene const &scene, NFS4::AIRoadProfile const &profile,
                      NFS4::AIRaceDecisionParameters const &parameters,
                      std::span<NFS4::AIRaceVehicleSnapshot const> vehicles,
                      std::span<NFS4::AIPlacedHazard const> placed,
                      std::span<NFS4::AIMovingHazard const> moving,
                      std::span<NFS4::AIPhysicalObstacle const> physical) -> NFS4::AIRaceDecision {
            auto decision = NFS4::DecideAIRace(scene, profile, parameters, vehicles, placed, moving, physical);
            if (!m_state.active || vehicles.empty()) return decision;

            std::size_t const self = parameters.lane.self;

            if (m_state.beTheCop) {
                // 扮演警察模式：已被逮捕的飙车族靠边停车；在逃飙车族极力高速逃窜
                auto spIt = std::find_if(m_speeders.begin(), m_speeders.end(),
                                         [self](SpeederUnit const &u) { return u.racerIndex == self; });
                if (spIt != m_speeders.end()) {
                    if (spIt->arrested) {
                        decision.speedMultiplier = 0.0f;
                        decision.lane.desiredSpeed = 0.0f;
                        decision.lane.lateralTarget = 3.2f;
                    } else {
                        // 在逃飙车族轻微减速等待被追近，但遇警车逼近会全力逃逸
                        float const d = _SignedRowDeltaMetres(vehicles[0].traffic.row, vehicles[self].traffic.row);
                        if (d > 140.f) {
                            decision.speedMultiplier = 0.78f;
                        } else {
                            decision.speedMultiplier = 1.04f;
                        }
                    }
                }
                return decision;
            }

            auto copIt = std::find_if(m_cops.begin(), m_cops.end(),
                                      [self](CopUnit const &u) { return u.racerIndex == self; });
            if (copIt == m_cops.end()) return decision;

            auto const &playerSnap = vehicles[0];
            auto const &copSnap = vehicles[self];
            float const deltaM = _SignedRowDeltaMetres(copSnap.traffic.row, playerSnap.traffic.row);
            float const absDelta = std::fabs(deltaM);
            float const playerSpeed = std::max(0.f, playerSnap.absoluteSpeed);

            float playerLateral = 0.f;
            if (m_racers[0]->vehicle->GetNFS4Simulation()) {
                auto const &pBody = m_racers[0]->vehicle->GetNFS4Simulation()->state.collision.body;
                auto const &row = scene.rows[playerSnap.traffic.row % scene.rows.size()];
                NFS4::Vector3 const rel{pBody.position.x - row.position.x, pBody.position.y - row.position.y, pBody.position.z - row.position.z};
                playerLateral = rel.x * row.basis[0] + rel.y * row.basis[1] + rel.z * row.basis[2];
            }

            float const heatBoost = 1.0f + 0.08f * static_cast<float>(m_state.heatLevel - 1);

            if (!copIt->engaged) {
                decision.speedMultiplier = 0.65f;
                decision.lane.desiredSpeed = std::min(decision.lane.desiredSpeed, 22.f);
            } else if (deltaM > 14.f) {
                float const catchup = std::clamp(1.14f + (deltaM / 180.f) * 0.20f, 1.14f, 1.38f) * heatBoost;
                decision.speedMultiplier = catchup;
                decision.lane.desiredSpeed = std::max(decision.lane.desiredSpeed * catchup, playerSpeed + 12.f);
                if (deltaM < 90.f) decision.lane.lateralTarget = playerLateral;
            } else if (absDelta <= 14.f) {
                decision.lane.lateralTarget = playerLateral;
                if (playerSpeed < 12.f) {
                    decision.speedMultiplier = 0.25f;
                    decision.lane.desiredSpeed = std::max(2.f, playerSpeed * 0.5f);
                } else {
                    decision.speedMultiplier = 1.08f * heatBoost;
                    decision.lane.desiredSpeed = std::max(14.f, playerSpeed * 0.96f);
                }
            } else if (deltaM < -14.f && deltaM > -95.f) {
                decision.lane.lateralTarget = playerLateral;
                decision.speedMultiplier = 0.88f;
                decision.lane.desiredSpeed = std::clamp(playerSpeed * 0.86f, 14.f, 52.f);
            } else {
                decision.speedMultiplier = 0.70f;
                decision.lane.desiredSpeed = std::clamp(playerSpeed * 0.72f, 16.f, 38.f);
            }

            return decision;
        };
    }

    void PursuitManager::_UpdateBeTheCop(float const deltaTime, glm::vec3 const &cameraPos, glm::vec3 const &cameraRight) {
        (void)cameraPos;
        (void)cameraRight;
        if (m_state.roadblockCooldown > 0.f) m_state.roadblockCooldown = std::max(0.f, m_state.roadblockCooldown - deltaTime);
        if (m_state.chopperCooldown > 0.f) m_state.chopperCooldown = std::max(0.f, m_state.chopperCooldown - deltaTime);

        auto &playerCar = *m_racers[0]->vehicle;
        playerCar.vehicleState.isPolice = true;
        playerCar.vehicleState.sirenActive = m_state.playerSirenOn;
        if (m_state.playerSirenOn) {
            playerCar.vehicleState.sirenPhase = std::fmod(playerCar.vehicleState.sirenPhase + deltaTime, 10.f);
        }
        m_state.sirenGain = m_state.playerSirenOn ? 0.58f : 0.f;
        m_state.sirenPitch = 1.0f;
        m_state.sirenPan = 0.f;

        if (m_state.patrolVictory || m_state.patrolTimeLeft <= 0.f) {
            m_patrolFinishTimer += deltaTime;
            return;
        }

        m_state.patrolTimeLeft = std::max(0.f, m_state.patrolTimeLeft - deltaTime);
        m_state.pursuitDuration += deltaTime;

        glm::vec3 const playerPos = playerCar.carBodyModel.position;
        unsigned const playerRow = m_racers[0]->RoadRow();
        _UpdateHazard(deltaTime, playerRow);

        SpeederUnit *nearestTarget = nullptr;
        float nearestDist = 9999.f;
        int arrestedCnt = 0;

        for (auto &sp : m_speeders) {
            if (sp.arrested) {
                ++arrestedCnt;
                continue;
            }
            auto &sCar = *m_racers[sp.racerIndex]->vehicle;
            float const d = glm::distance(playerPos, sCar.carBodyModel.position);
            if (d < nearestDist) {
                nearestDist = d;
                nearestTarget = &sp;
            }
            // 开警笛近距逼停飙车族（起跑保护 5 秒后生效，距离 < 18m 且对方速度 < 55 km/h）
            float const sKph = std::abs(sCar.GetSpeedKmHour());
            if (m_state.pursuitDuration >= 5.0f && m_state.playerSirenOn && d < 18.f && sKph < 55.f) {
                sp.arrestProgress = std::min(1.f, sp.arrestProgress + deltaTime * 0.42f);
                if (sp.arrestProgress >= 1.f) {
                    sp.arrested = true;
                    ++arrestedCnt;
                    m_state.ticketsIssued = arrestedCnt;
                    m_state.totalFines += 1500;
                    _TriggerBanner(std::format("SUSPECT ARRESTED! ({}/{})  +$1,500 FINE",
                                               arrestedCnt, m_state.totalSpeeders), 3.2f, false);
                }
            } else {
                sp.arrestProgress = std::max(0.f, sp.arrestProgress - deltaTime * 0.35f);
            }
        }

        m_state.arrestsCount = arrestedCnt;
        if (nearestTarget) {
            auto const &tAgent = m_racers[nearestTarget->racerIndex];
            m_state.targetSpeederName = tAgent->name;
            m_state.targetSpeederDist = nearestDist;
            m_state.targetSpeederKph = std::abs(tAgent->vehicle->GetSpeedKmHour());
            m_state.arrestProgress = nearestTarget->arrestProgress;
            m_state.nearestCopDist = nearestDist;
            if (m_state.chopperActive) {
                glm::vec3 const tFwd = tAgent->vehicle->carBodyModel.orientation * glm::vec3(0, 0, -1);
                _UpdateChopper(deltaTime, tAgent->vehicle->carBodyModel.position, tFwd);
            }
        } else {
            m_state.arrestProgress = 0.f;
            m_state.patrolVictory = true;
            _TriggerBanner("ALL SPEEDERS ARRESTED! PATROL COMPLETE!", 5.0f, false);
        }

        if (m_state.patrolTimeLeft <= 0.f && !m_state.patrolVictory) {
            _TriggerBanner("PATROL SHIFT ENDED!", 4.0f, true);
        }
    }

    void PursuitManager::Update(float const deltaTime, glm::vec3 const &cameraPos, glm::vec3 const &cameraRight) {
        if (!m_state.active || deltaTime <= 0.f || m_racers.empty()) return;

        if (m_state.bannerTimer > 0.f) {
            m_state.bannerTimer = std::max(0.f, m_state.bannerTimer - deltaTime);
            if (m_state.bannerTimer <= 0.f) m_state.bannerText.clear();
        }
        if (m_state.beTheCop) {
            _UpdateBeTheCop(deltaTime, cameraPos, cameraRight);
            return;
        }
        if (m_ticketImmunity > 0.f) {
            m_ticketImmunity = std::max(0.f, m_ticketImmunity - deltaTime);
        }

        if (m_state.busted) {
            m_bustedFinishTimer += deltaTime;
            m_state.sirenGain = 0.65f;
            return;
        }

        auto &playerCar = *m_racers[0]->vehicle;
        glm::vec3 const playerPos = playerCar.carBodyModel.position;
        float const playerKph = playerCar.GetSpeedKmHour();
        unsigned const playerRow = m_racers[0]->RoadRow();

        float minDist = 9999.f;
        bool nearestInFront = false;
        int engagedCount = 0;
        glm::vec3 nearestCopPos = playerPos;
        glm::vec3 nearestCopVel{0.f};

        for (auto &cop : m_cops) {
            if (cop.redeployCooldown > 0.f) cop.redeployCooldown = std::max(0.f, cop.redeployCooldown - deltaTime);
            auto &copCar = *m_racers[cop.racerIndex]->vehicle;
            glm::vec3 const copPos = copCar.carBodyModel.position;
            float const dist = glm::distance(playerPos, copPos);

            if (!cop.engaged && (dist < 145.f && (playerKph > 65.f || m_state.inPursuit))) {
                cop.engaged = true;
                copCar.vehicleState.sirenActive = true;
            }
            if (cop.engaged) {
                ++engagedCount;
                copCar.vehicleState.sirenActive = true;
                copCar.vehicleState.sirenPhase = std::fmod(copCar.vehicleState.sirenPhase + deltaTime, 10.f);
            }
            if (dist < minDist) {
                minDist = dist;
                nearestCopPos = copPos;
                float const rowDelta = _SignedRowDeltaMetres(playerRow, m_racers[cop.racerIndex]->RoadRow());
                nearestInFront = (rowDelta >= 0.f);
                if (auto const *sim = copCar.GetNFS4Simulation()) {
                    auto const &v = sim->state.collision.body.velocity;
                    nearestCopVel = glm::vec3(-v.x, v.y, v.z);
                }
            }
            if (cop.engaged && cop.redeployCooldown <= 0.f && dist > 480.f) {
                int const rowsAhead = std::max(26, static_cast<int>(260.f / std::max(m_avgRowLength, 2.f)));
                _RedeployCopAhead(cop, playerRow, rowsAhead);
            }
        }

        m_state.nearestCopDist = minDist;
        m_state.nearestCopInFront = nearestInFront;
        m_state.activeCopCount = engagedCount;

        if (engagedCount > 0) {
            m_state.inPursuit = true;
            m_state.pursuitDuration += deltaTime;

            int desiredHeat = m_state.heatLevel;
            if (m_state.pursuitDuration >= 50.f || m_state.ticketsIssued >= 2) desiredHeat = std::max(desiredHeat, 3);
            else if (m_state.pursuitDuration >= 22.f || m_state.ticketsIssued >= 1) desiredHeat = std::max(desiredHeat, 2);
            if (desiredHeat > m_state.heatLevel) {
                m_state.heatLevel = desiredHeat;
                m_state.maxHeatLevel = std::max(m_state.maxHeatLevel, desiredHeat);
                if (desiredHeat >= 2 && m_chopperCar && !m_state.chopperActive) {
                    m_state.chopperActive = true;
                    m_chopperTimer = 38.f;
                    _RebuildExtraRenderList();
                }
                _TriggerBanner(desiredHeat == 3 ? "HEAT LEVEL 3 - SPIKE STRIPS & CHOPPER!"
                                                : "HEAT LEVEL 2 - ROADBLOCKS & CHOPPER!", 3.2f, true);
            }
        }

        // 驱动 3D 空中警用直升机追光
        if (m_state.chopperActive) {
            glm::vec3 const pFwd = playerCar.carBodyModel.orientation * glm::vec3(0, 0, -1);
            _UpdateChopper(deltaTime, playerPos, pFwd);
        }

        // 逃脱判定
        if (m_state.inPursuit && minDist > 230.f && playerKph > 55.f) {
            m_evadeSeconds += deltaTime;
            m_state.evadeProgress = std::clamp(m_evadeSeconds / 8.0f, 0.f, 1.f);
            if (m_evadeSeconds >= 8.0f) {
                m_state.inPursuit = false;
                m_evadeSeconds = 0.f;
                m_state.evadeProgress = 0.f;
                for (auto &cop : m_cops) {
                    cop.engaged = false;
                    m_racers[cop.racerIndex]->vehicle->vehicleState.sirenActive = false;
                }
                _TriggerBanner("EVADED POLICE!", 2.6f, false);
            }
        } else {
            m_evadeSeconds = std::max(0.f, m_evadeSeconds - deltaTime * 1.5f);
            m_state.evadeProgress = std::clamp(m_evadeSeconds / 8.0f, 0.f, 1.f);
        }

        // 逼停开罚单与逮捕判定（3 罚单 = BUSTED）
        if (m_state.inPursuit && m_ticketImmunity <= 0.f && minDist < 15.f && std::fabs(playerKph) < 28.f) {
            m_state.arrestProgress = std::min(1.f, m_state.arrestProgress + deltaTime * 0.36f);
            if (m_state.arrestProgress >= 1.f) {
                m_state.arrestProgress = 0.f;
                ++m_state.ticketsIssued;
                int const fine = 500 * m_state.heatLevel;
                m_state.totalFines += fine;
                if (m_state.ticketsIssued >= m_state.maxTickets) {
                    m_state.busted = true;
                    _TriggerBanner(std::format("BUSTED! 3 TICKETS - TOTAL FINES ${}", m_state.totalFines), 5.0f, true);
                } else {
                    m_ticketImmunity = 7.0f;
                    _TriggerBanner(std::format("SPEEDING TICKET {}/{} - FINE ${}!",
                                               m_state.ticketsIssued, m_state.maxTickets, fine), 3.4f, true);
                }
            }
        } else {
            m_state.arrestProgress = std::max(0.f, m_state.arrestProgress - deltaTime * 0.55f);
        }

        _UpdateHazard(deltaTime, playerRow);

        // 警笛距离衰减、多普勒频移与左右立体声声像
        if (engagedCount > 0 && minDist < 180.f) {
            float const norm = std::clamp(1.f - minDist / 180.f, 0.f, 1.f);
            m_state.sirenGain = norm * norm * 0.78f;
            glm::vec3 const toCop = nearestCopPos - cameraPos;
            float const camDist = std::max(0.5f, glm::length(toCop));
            glm::vec3 const dir = toCop / camDist;
            m_state.sirenPan = std::clamp(glm::dot(dir, cameraRight), -1.f, 1.f);
            float const relRadial = glm::dot(nearestCopVel, dir);
            m_state.sirenPitch = std::clamp(1.f - relRadial / 240.f, 0.85f, 1.18f);
        } else {
            m_state.sirenGain = 0.f;
            m_state.sirenPitch = 1.f;
            m_state.sirenPan = 0.f;
        }
    }
} // namespace OpenNFS
