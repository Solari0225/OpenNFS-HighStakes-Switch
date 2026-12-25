#include "MiniMapRenderer.h"

#include "../Config.h"
#include "../Physics/Car.h"
#include "../Race/Agents/CarAgent.h"
#include "RaceHudRenderer.h"
#include <GL/glew.h>
#include <algorithm>
#include <cmath>
#include <imgui.h>

namespace OpenNFS {
    namespace {
        ImU32 MapDotTint(glm::vec3 const &c, bool isPlayer, int idx) {
            if (isPlayer) {
                // 1:1 原版红球标（若玩家选亮色也可辨识，原版实机玩家为醒目鲜红立体珠子）
                return IM_COL32(236, 42, 34, 255);
            }
            float const lum = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
            if (lum < 0.34f) {
                static constexpr ImU32 kPalette[6] = {
                    IM_COL32(246, 212, 54, 255),  // 明黄
                    IM_COL32(232, 238, 245, 255), // 银白
                    IM_COL32(72, 138, 252, 255),  // 天蓝
                    IM_COL32(248, 152, 48, 255),  // 亮橙
                    IM_COL32(95, 232, 145, 255),  // 翠绿
                    IM_COL32(210, 140, 250, 255)  // 浅紫
                };
                return kPalette[idx % 6];
            }
            float const boost = lum < 0.6f ? (0.65f / std::max(lum, 0.2f)) : 1.0f;
            return ImGui::ColorConvertFloat4ToU32({
                std::clamp(c.r * boost, 0.25f, 1.f),
                std::clamp(c.g * boost, 0.25f, 1.f),
                std::clamp(c.b * boost, 0.25f, 1.f),
                1.f
            });
        }
    } // namespace

    void MiniMapRenderer::_Rescale() {
        left = -1000.f;
        right = 1000.f;
        bottom = -1000.f;
        top = 1000.f;
        projectionMatrix = glm::ortho(left, right, bottom, top, -1.0f, 1.0f);
    }

    MiniMapRenderer::~MiniMapRenderer() {
        m_miniMapShader.cleanup();
    }

    void MiniMapRenderer::Render(std::shared_ptr<Track> const &track, std::vector<std::shared_ptr<CarAgent>> const &racers,
                                 int windowWidth, int windowHeight, GLuint ballTex, bool origTopLeftHud) {
        if (!Config::get().display.legacyMinimap) {
            DrawClassic(*track, racers, ballTex, origTopLeftHud);
            return;
        }
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        int const minimapSize = static_cast<int>(std::min(windowWidth, windowHeight) * kMinimapFraction);
        glViewport(kMinimapPadding, kMinimapPadding, minimapSize, minimapSize);

        this->_Rescale();

        m_miniMapShader.use();
        m_miniMapShader.loadProjectionMatrix(projectionMatrix);
        m_miniMapShader.loadColour(glm::vec3(1.f, 1.f, 1.f));

        glm::mat4 const rotationMat{glm::rotate(glm::mat4(1.f), glm::radians(270.f), glm::vec3(-1.0, 0.0, 0.0))};

        for (auto const &trackBlockEntities : track->perTrackblockEntities) {
            for (auto const &entity : trackBlockEntities) {
                if (entity->Type() != LibOpenNFS::EntityType::ROAD) continue;
                m_miniMapShader.loadTransformationMatrix(rotationMat * entity->Model().ModelMatrix);
                m_miniMapShader.loadLayer(1);
                entity->Model().Render();
            }
        }

        for (auto &racer : racers) {
            m_miniMapShader.loadColour(racer->vehicle->vehicleState.colour);
            auto racerMatrix{
                glm::scale(rotationMat * racer->vehicle->carBodyModel.ModelMatrix, glm::vec3(kVehicleScale, kVehicleScale, kVehicleScale))};
            m_miniMapShader.loadTransformationMatrix(racerMatrix);
            m_miniMapShader.loadLayer(0);
            racer->vehicle->carBodyModel.Render();
        }

        m_miniMapShader.unbind();
        m_miniMapShader.HotReload();

        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }

    void MiniMapRenderer::DrawClassic(Track const &track, std::vector<std::shared_ptr<CarAgent>> const &racers,
                                      GLuint ballTex, bool origTopLeftHud) {
        if (m_mode == 3 || track.Assets().virtualRoad.empty() || racers.empty()) return;
        if (m_cachedTrack != &track) {
            m_outline.clear();
            for (auto const &row : track.Assets().virtualRoad)
                m_outline.emplace_back(row.position.x, row.position.z);
            m_mapMinimum = m_mapMaximum = m_outline.front();
            for (auto point : m_outline) {
                m_mapMinimum = glm::min(m_mapMinimum, point);
                m_mapMaximum = glm::max(m_mapMaximum, point);
            }
            m_cachedTrack = &track;
        }
        auto const display = ImGui::GetIO().DisplaySize;
        float const uiScale = std::min(display.x / 640.f, display.y / 480.f);
        bool const local = (m_mode == 0), centred = (m_mode == 2);

        ImVec2 origin{}, size{};
        if (centred) {
            size = {340.f * uiScale, 310.f * uiScale};
            origin = {(display.x - size.x) * 0.5f, (display.y - size.y) * 0.5f};
        } else if (origTopLeftHud) {
            // 严丝合缝落在左上角原版 LAP+Map 整合盒内部下半区
            ImVec2 box0, box1, inner0, inner1;
            RaceHudRenderer::ComputeOrigMapRects(display, box0, box1, inner0, inner1);
            origin = inner0;
            size = {inner1.x - inner0.x, inner1.y - inner0.y};
        } else {
            // 兼容 hud0 右下小地图布局
            size = {92.f * uiScale, 108.f * uiScale};
            origin = {display.x - 4.f * uiScale - size.x, display.y - 26.f * uiScale - size.y};
        }

        auto const &player = *racers.front()->vehicle;
        glm::vec2 const centre =
            local ? glm::vec2(player.carBodyModel.position.x, player.carBodyModel.position.z) : (m_mapMinimum + m_mapMaximum) * .5f;
        auto forward3 = player.carBodyModel.orientation * glm::vec3(0, 0, 1);
        glm::vec2 forward(forward3.x, forward3.z);
        if (glm::dot(forward, forward) > .001f) forward = glm::normalize(forward);
        else forward = {0, 1};

        float const pad = centred ? 22.f * uiScale : 10.f * uiScale;
        float const mapScale = local ? std::min(size.x, size.y) / 210.f
                                     : std::min((size.x - pad * 2.f) / std::max(1.f, m_mapMaximum.x - m_mapMinimum.x),
                                                (size.y - pad * 2.f) / std::max(1.f, m_mapMaximum.y - m_mapMinimum.y));
        auto project = [&](glm::vec2 point) {
            point -= centre;
            if (local)
                point = {glm::dot(point, glm::vec2(forward.y, -forward.x)), glm::dot(point, forward)};
            return ImVec2(origin.x + size.x * .5f + point.x * mapScale * m_zoom,
                          origin.y + size.y * .5f - point.y * mapScale * m_zoom);
        };

        auto &draw = *ImGui::GetBackgroundDrawList();
        if (!centred && !origTopLeftHud) {
            draw.AddRectFilled(origin, {origin.x + size.x, origin.y + size.y}, IM_COL32(2, 4, 9, 218), 5.f * uiScale);
            draw.AddRect(origin, {origin.x + size.x, origin.y + size.y}, IM_COL32(72, 202, 196, 245), 5.f * uiScale, 0, 1.5f * uiScale);
        }

        draw.PushClipRect(origin, {origin.x + size.x, origin.y + size.y}, true);

        // 1. 1999 原版标志性暗绿雷达网格底（仅在角落小地图内绘制，居中大图保持透明不挡路）
        if (!centred) {
            float const step = 9.5f * uiScale;
            ImU32 const gridCol = IM_COL32(14, 92, 26, 170);
            for (float gx = origin.x + step * 0.5f; gx < origin.x + size.x; gx += step) {
                draw.AddLine({gx, origin.y}, {gx, origin.y + size.y}, gridCol, 1.0f);
            }
            for (float gy = origin.y + step * 0.5f; gy < origin.y + size.y; gy += step) {
                draw.AddLine({origin.x, gy}, {origin.x + size.x, gy}, gridCol, 1.0f);
            }
        }

        // 2. 抽稀后的清晰闭合赛道白色轮廓线（≤120 点高性能单次提交）
        std::size_t const totalPts = m_outline.size();
        std::size_t const stride = std::max<std::size_t>(1, totalPts / 120);
        std::vector<ImVec2> poly;
        poly.reserve((totalPts / stride) + 2);
        for (std::size_t i = 0; i < totalPts; i += stride) {
            poly.push_back(project(m_outline[i]));
        }
        if (poly.size() >= 2) {
            draw.AddPolyline(poly.data(), static_cast<int>(poly.size()), IM_COL32(0, 0, 0, 195), ImDrawFlags_Closed, 3.2f * uiScale);
            draw.AddPolyline(poly.data(), static_cast<int>(poly.size()), IM_COL32(236, 240, 242, 248), ImDrawFlags_Closed, 1.55f * uiScale);

            // 3. 原版白色起跑/终点交叉斜线（垂直于起点赛道方向）
            ImVec2 const p0 = poly[0];
            ImVec2 const p1 = poly[1];
            float const dx = p1.x - p0.x, dy = p1.y - p0.y;
            float const len = std::hypot(dx, dy);
            if (len > 0.001f) {
                float const nx = (-dy / len) * 6.8f * uiScale;
                float const ny = (dx / len) * 6.8f * uiScale;
                draw.AddLine({p0.x - nx, p0.y - ny}, {p0.x + nx, p0.y + ny}, IM_COL32(0, 0, 0, 210), 3.0f * uiScale);
                draw.AddLine({p0.x - nx, p0.y - ny}, {p0.x + nx, p0.y + ny}, IM_COL32(246, 248, 250, 255), 1.6f * uiScale);
            }
        }

        // 4. 车辆标记：优先使用原版 hud98.qfs 3D 立体光泽圆球 (1555)，先画 AI 再画玩家防遮挡
        int aiIdx = 0;
        for (int pass = 0; pass < 2; ++pass) {
            for (std::size_t i = 0; i < racers.size(); ++i) {
                bool const isPlayer = (i == 0);
                if ((pass == 0 && isPlayer) || (pass == 1 && !isPlayer)) continue;
                auto const &car = *racers[i]->vehicle;
                ImVec2 const p = project({car.carBodyModel.position.x, car.carBodyModel.position.z});
                ImU32 const tint = MapDotTint(car.vehicleState.colour, isPlayer, isPlayer ? 0 : aiIdx++);
                float const r = (isPlayer ? 6.4f : 5.1f) * uiScale;
                if (ballTex) {
                    draw.AddCircleFilled({p.x + 1.f * uiScale, p.y + 1.2f * uiScale}, r * 0.92f, IM_COL32(0, 0, 0, 155), 14);
                    draw.AddImage(ballTex, {p.x - r, p.y - r}, {p.x + r, p.y + r}, {0.f, 0.f}, {1.f, 1.f}, tint);
                } else {
                    draw.AddCircleFilled(p, r, IM_COL32(0, 0, 0, 230), 14);
                    draw.AddCircleFilled(p, r * 0.72f, tint, 14);
                }
            }
        }

        draw.PopClipRect();
    }
} // namespace OpenNFS
