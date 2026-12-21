#include "ReplaySystem.h"
#include "../Config.h"
#include "../Physics/Car.h"
#include "../UI/UIAssets.h"
#include "../Util/Localization.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

namespace OpenNFS {
    void ReplaySystem::Reset() {
        m_frames.clear();
        m_recordAccum = 0.f;
        m_recordTime = 0.f;
        m_active = false;
        m_paused = false;
        m_playTime = 0.f;
        m_speed = 1.0f;
        m_tvAnchorInit = false;
    }

    void ReplaySystem::RecordFrame(float const deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers) {
        if (m_active || deltaTime <= 0.f || racers.empty()) return;
        m_recordTime += deltaTime;
        m_recordAccum += deltaTime;
        if (!m_frames.empty() && m_recordAccum < kSampleInterval) return;
        m_recordAccum = 0.f;

        Frame f;
        f.time = m_recordTime;
        f.cars.reserve(racers.size());
        for (auto const &r : racers) {
            CarPose p;
            p.pos = r->vehicle->carBodyModel.position;
            p.rot = r->vehicle->carBodyModel.orientation;
            p.speedKph = std::abs(r->vehicle->GetSpeedKmHour());
            p.headlights = r->vehicle->vehicleState.headlightsActive;
            p.siren = r->vehicle->vehicleState.sirenActive;
            f.cars.push_back(p);
        }
        if (m_frames.size() >= kMaxFrames) {
            m_frames.erase(m_frames.begin());
        }
        m_frames.push_back(std::move(f));
    }

    float ReplaySystem::Duration() const {
        if (m_frames.size() < 2) return 0.f;
        return std::max(0.01f, m_frames.back().time - m_frames.front().time);
    }

    bool ReplaySystem::BeginReplay() {
        if (m_frames.empty()) return false;
        if (m_frames.size() == 1) {
            Frame copy = m_frames.front();
            copy.time += 0.5f;
            m_frames.push_back(std::move(copy));
        }
        m_active = true;
        m_paused = false;
        m_playTime = 0.f;
        m_speed = 1.0f;
        m_camMode = ReplayCameraMode::TvTrackside;
        m_tvAnchorInit = false;
        m_tvAnchorTimer = 0.f;
        return true;
    }

    void ReplaySystem::ExitReplay() {
        m_active = false;
        m_paused = false;
    }

    void ReplaySystem::StepSpeed(int const delta) {
        constexpr float kSpeeds[]{0.5f, 1.0f, 2.0f};
        int idx = 1;
        if (m_speed < 0.75f) idx = 0;
        else if (m_speed > 1.5f) idx = 2;
        idx = std::clamp(idx + delta, 0, 2);
        m_speed = kSpeeds[idx];
    }

    void ReplaySystem::CycleCamera() {
        m_camMode = static_cast<ReplayCameraMode>((static_cast<int>(m_camMode) + 1) % 3);
        m_tvAnchorInit = false;
    }

    void ReplaySystem::UpdatePlayback(float const deltaTime, std::vector<std::shared_ptr<CarAgent>> const &racers,
                                      std::shared_ptr<Track> const &track, BaseCamera &outCamera) {
        if (!m_active || m_frames.size() < 2 || racers.empty()) return;
        float const dur = Duration();
        if (!m_paused) {
            m_playTime += deltaTime * m_speed;
            if (m_playTime > dur) m_playTime = std::fmod(m_playTime, dur);
            if (m_playTime < 0.f) m_playTime = 0.f;
        }

        float const targetT = m_frames.front().time + m_playTime;
        auto it = std::lower_bound(m_frames.begin(), m_frames.end(), targetT,
                                   [](Frame const &a, float t) { return a.time < t; });
        std::size_t i1 = static_cast<std::size_t>(std::distance(m_frames.begin(), it));
        if (i1 == 0) i1 = 1;
        if (i1 >= m_frames.size()) i1 = m_frames.size() - 1;
        std::size_t const i0 = i1 - 1;

        auto const &f0 = m_frames[i0];
        auto const &f1 = m_frames[i1];
        float const span = std::max(0.0001f, f1.time - f0.time);
        float const alpha = std::clamp((targetT - f0.time) / span, 0.f, 1.f);

        glm::vec3 focusPos{0.f};
        glm::quat focusRot{1, 0, 0, 0};

        // 默认跟拍玩家；若玩家全程未挪动且有其他车辆在高速飞驰（如自动回放演示），跟拍最快的那台车
        std::size_t focusIdx = 0;
        std::size_t const n = std::min(racers.size(), std::min(f0.cars.size(), f1.cars.size()));
        if (n > 1 && m_frames.size() >= 2 && m_frames.front().cars.size() == n && m_frames.back().cars.size() == n) {
            float const pTravel = glm::distance(m_frames.front().cars[0].pos, m_frames.back().cars[0].pos);
            if (pTravel < 4.0f) {
                float bestTravel = pTravel;
                for (std::size_t c = 1; c < n; ++c) {
                    float const t = glm::distance(m_frames.front().cars[c].pos, m_frames.back().cars[c].pos);
                    if (t > bestTravel) {
                        bestTravel = t;
                        focusIdx = c;
                    }
                }
            }
        }

        for (std::size_t c = 0; c < n; ++c) {
            glm::vec3 const pos = glm::mix(f0.cars[c].pos, f1.cars[c].pos, alpha);
            glm::quat const rot = glm::normalize(glm::slerp(f0.cars[c].rot, f1.cars[c].rot, alpha));
            btTransform tf;
            tf.setOrigin(btVector3(pos.x, pos.y, pos.z));
            tf.setRotation(btQuaternion(rot.x, rot.y, rot.z, rot.w));
            racers[c]->vehicle->UpdateMeshesToTransform(tf, true);
            racers[c]->vehicle->vehicleState.headlightsActive = f0.cars[c].headlights;
            racers[c]->vehicle->vehicleState.sirenActive = f0.cars[c].siren;
            if (f0.cars[c].siren) {
                racers[c]->vehicle->vehicleState.sirenPhase = std::fmod(m_playTime * 1.4f, 10.f);
            }
            if (c == focusIdx) {
                focusPos = pos;
                focusRot = rot;
            }
        }

        glm::vec3 const fwd = glm::normalize(focusRot * glm::vec3(0.f, 0.f, -1.f));
        glm::vec3 const up(0.f, 1.f, 0.f);
        glm::vec3 const right = glm::normalize(glm::cross(fwd, up));

        glm::vec3 camPos = focusPos - fwd * 7.5f + up * 2.5f;
        glm::vec3 lookTarget = focusPos + up * 0.7f;

        if (m_camMode == ReplayCameraMode::TvTrackside) {
            m_tvAnchorTimer -= deltaTime;
            float const anchorDist = glm::distance(m_tvAnchorPos, focusPos);
            if (!m_tvAnchorInit || m_tvAnchorTimer <= 0.f || anchorDist > 72.f) {
                // 在车体前方弯心外侧选一个路边电视转播固定机位！
                m_tvAnchorPos = focusPos + fwd * 22.f + right * 6.5f + up * 3.6f;
                if (track && !track->Assets().virtualRoad.empty()) {
                    auto const &vr = track->Assets().virtualRoad;
                    float bestD = 99999.f;
                    std::size_t bestIdx = 0;
                    for (std::size_t k = 0; k < vr.size(); k += 2) {
                        float const d = glm::distance(vr[k].position, focusPos);
                        if (d < bestD) { bestD = d; bestIdx = k; }
                    }
                    std::size_t const aheadIdx = (bestIdx + 3) % vr.size();
                    auto const &p = vr[aheadIdx];
                    glm::vec3 const vUp = glm::length(p.normal) > 1e-3f ? glm::normalize(p.normal) : up;
                    glm::vec3 const vFwd = glm::length(p.forward) > 1e-3f ? glm::normalize(p.forward) : fwd;
                    glm::vec3 const vRight = glm::normalize(glm::cross(vFwd, vUp));
                    m_tvAnchorPos = p.position + vRight * 3.8f + vUp * 2.6f;
                }
                m_tvAnchorTimer = 4.2f;
                m_tvAnchorInit = true;
            }
            camPos = m_tvAnchorPos;
            lookTarget = focusPos + up * 0.8f;
        } else if (m_camMode == ReplayCameraMode::Helicopter) {
            m_heliAngle += deltaTime * 0.45f;
            camPos = focusPos + fwd * 10.f + right * (std::cos(m_heliAngle) * 14.f) + up * 11.f;
            lookTarget = focusPos + up * 0.6f;
        } else {
            camPos = focusPos - fwd * 6.8f + up * 2.2f;
            lookTarget = focusPos + fwd * 4.f + up * 0.6f;
        }

        uint32_t const w = Config::get().windowSizeX ? Config::get().windowSizeX : Config::get().resX;
        uint32_t const h = Config::get().windowSizeY ? Config::get().windowSizeY : Config::get().resY;
        float const aspect = (w > 0 && h > 0) ? static_cast<float>(w) / static_cast<float>(h) : (16.f / 9.f);
        outCamera.position = camPos;
        outCamera.projectionMatrix = glm::perspective(glm::radians(56.f), aspect, 0.25f, 2000.f);
        outCamera.viewMatrix = glm::lookAt(camPos, lookTarget, up);
        outCamera.UpdateFrustum();
    }

    void ReplaySystem::DrawHud() const {
        if (!m_active) return;
        auto &draw = *ImGui::GetForegroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 1280.f, display.y / 720.f);
        auto const assets = UIAssets::Acquire();
        GLuint atlas = 0;
        if (assets) {
            if (auto it = assets->images.find("nfs4HudAtlas"); it != assets->images.end()) atlas = it->second.textureID;
        }

        // 顶部左侧 1999 原版广播录像标识：复用 hud98.qfs -> 4444 电影摄影机图标 + 金属蓝槽 + NFS 徽标
        bool const blink = std::fmod(m_playTime * 2.f, 1.f) < 0.6f;
        char const *camLabel = m_camMode == ReplayCameraMode::TvTrackside ? "TV TRACKSIDE"
                             : (m_camMode == ReplayCameraMode::Helicopter ? "HELI CAM" : "CHASE CAM");
        std::string const tag = Loc::TranslateUI(std::format("REPLAY  {}  {:.1f}x", m_paused ? "PAUSED" : camLabel, m_speed));
        float const tx = 24.f * scale;
        float const ty = 18.f * scale;
        float const boxW = 396.f * scale;
        float const boxH = 44.f * scale;
        if (atlas) {
            draw.AddImage(atlas, {tx, ty}, {tx + boxW, ty + boxH},
                          {0.f, 129.f / 256.f}, {113.f / 256.f, 144.f / 256.f}, IM_COL32(210, 230, 255, 228));
            // 1999 原版摄影机图标 (170,225)-(208,255)
            draw.AddImage(atlas, {tx + 8.f * scale, ty + 6.f * scale}, {tx + 46.f * scale, ty + 36.f * scale},
                          {170.f / 256.f, 225.f / 256.f}, {208.f / 256.f, 255.f / 256.f},
                          blink ? IM_COL32(255, 232, 118, 255) : IM_COL32(180, 218, 255, 235));
            // 右上角 1999 原版银蓝 NFS 水印徽标 (150,160)-(255,200)
            draw.AddImage(atlas, {display.x - 148.f * scale, ty + 2.f * scale}, {display.x - 22.f * scale, ty + 48.f * scale},
                          {150.f / 256.f, 160.f / 256.f}, {255.f / 256.f, 200.f / 256.f}, IM_COL32(255, 255, 255, 225));
        } else {
            draw.AddRectFilled({tx, ty}, {tx + boxW, ty + boxH}, IM_COL32(6, 16, 36, 212), 5.f * scale);
        }
        draw.AddRect({tx, ty}, {tx + boxW, ty + boxH}, IM_COL32(0, 195, 210, 240), 4.f * scale, 0, 1.5f * scale);
        draw.AddText(ImGui::GetFont(), 19.f * scale, {tx + 54.f * scale + scale, ty + 12.f * scale + scale}, IM_COL32(0, 0, 0, 230), tag.c_str());
        draw.AddText(ImGui::GetFont(), 19.f * scale, {tx + 54.f * scale, ty + 12.f * scale}, IM_COL32(255, 232, 108, 255), tag.c_str());

        // 底部 1999 原版回放控制台：复用 4444 播放/暂停图标 + 金属蓝进度槽 + 青白发光滑块头
        float const barH = 68.f * scale;
        float const y0 = display.y - barH;
        draw.AddRectFilled({0.f, y0}, {display.x, display.y}, IM_COL32(4, 12, 30, 218));
        draw.AddLine({0.f, y0}, {display.x, y0}, IM_COL32(0, 195, 210, 240), 2.f * scale);

        float const dur = Duration();
        float const ratio = dur > 0.f ? std::clamp(m_playTime / dur, 0.f, 1.f) : 0.f;
        float const px0 = 64.f * scale;
        float const px1 = display.x - 36.f * scale;
        float const py = y0 + 13.f * scale;
        float const trackH = 16.f * scale;
        if (atlas) {
            // 原版播放/暂停状态图标
            if (m_paused) {
                draw.AddImage(atlas, {24.f * scale, py - 2.f * scale}, {46.f * scale, py + trackH + 4.f * scale},
                              {130.f / 256.f, 93.f / 256.f}, {143.f / 256.f, 112.f / 256.f}, IM_COL32(255, 224, 96, 255));
            } else {
                draw.AddImage(atlas, {24.f * scale, py - 2.f * scale}, {48.f * scale, py + trackH + 4.f * scale},
                              {142.f / 256.f, 93.f / 256.f}, {158.f / 256.f, 112.f / 256.f}, IM_COL32(110, 232, 255, 255));
            }
            // 原版深蓝金属槽 + 亮蓝填充条 + 青白发光滑块头 (x=0..113 零杂边)
            draw.AddImage(atlas, {px0, py}, {px1, py + trackH},
                          {0.f, 129.f / 256.f}, {113.f / 256.f, 144.f / 256.f}, IM_COL32(220, 235, 255, 235));
            if (ratio > 0.002f) {
                draw.AddImage(atlas, {px0, py}, {px0 + (px1 - px0) * ratio, py + trackH},
                              {0.f, 160.f / 256.f}, {113.f / 256.f * ratio, 176.f / 256.f}, IM_COL32(160, 235, 255, 255));
            }
            float const knobW = 34.f * scale;
            float const kx = px0 + (px1 - px0 - knobW) * ratio;
            draw.AddImage(atlas, {kx, py - 2.f * scale}, {kx + knobW, py + trackH + 2.f * scale},
                          {66.f / 256.f, 144.f / 256.f}, {93.f / 256.f, 158.f / 256.f});
        } else {
            draw.AddRectFilled({px0, py}, {px1, py + 8.f * scale}, IM_COL32(24, 48, 88, 220), 3.f * scale);
            draw.AddRectFilled({px0, py}, {px0 + (px1 - px0) * ratio, py + 8.f * scale}, IM_COL32(246, 200, 65, 255), 3.f * scale);
        }

        std::string const timeTxt = std::format("{:02d}:{:02d} / {:02d}:{:02d}",
                                                int(m_playTime) / 60, int(m_playTime) % 60,
                                                int(dur) / 60, int(dur) % 60);
        draw.AddText(ImGui::GetFont(), 18.f * scale, {px0, y0 + 38.f * scale}, IM_COL32(255, 228, 102, 255), timeTxt.c_str());

        std::string const hint = Loc::TranslateUI("A Play/Pause    L / R Speed (0.5x/1x/2x)    X Camera    Y Restart    B / + Exit Replay");
        draw.AddText(ImGui::GetFont(), 17.f * scale, {px0 + 160.f * scale, y0 + 39.f * scale}, IM_COL32(218, 238, 255, 245), hint.c_str());
    }
} // namespace OpenNFS
