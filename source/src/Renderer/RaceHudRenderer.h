#pragma once

#include "../Camera/BaseCamera.h"
#include "../Race/PursuitManager.h"
#include "../Race/RaceField.h"
#include "../Race/RaceStanding.h"
#include "../Race/RaceTelemetry.h"
#include <Common/NFSVersion.h>
#include <Entities/BitmapFont.h>
#include <GL/glew.h>
#include <Shared/HUD/HudLayout.h>
#include <array>
#include <imgui.h>

namespace OpenNFS {
    using LibOpenNFS::Shared::HudLayout;
    using LibOpenNFS::Shared::HudRectangle;
    // Owns only HUD resources and presentation; receives a read-only telemetry snapshot.
    class RaceHudRenderer {
      public:
        RaceHudRenderer() = default;
        ~RaceHudRenderer();
        RaceHudRenderer(RaceHudRenderer const &) = delete;
        RaceHudRenderer &operator=(RaceHudRenderer const &) = delete;
        bool Draw(RaceTelemetry const &telemetry, NFSVersion version, bool metric,
                  std::optional<RaceStanding> const &standing = {}, bool analog = true, GLuint rearView = 0,
                  bool night = false, bool cornerMapVisible = true);
        std::optional<HudRectangle> RearViewRectangle(NFSVersion version, int redlineRpm);
        void DrawField(std::span<RaceFieldEntry const> field, std::optional<RaceStanding> const &standing = {});
        void DrawDamageGauge(float overallDamage, std::array<float, 6> const &zones);
        void DrawPursuitHud(PursuitHudState const &pursuit, BaseCamera const &camera, float totalTime);
        void DrawMenuText(ImDrawList &draw, std::string const &text, ImVec2 centre, float scale, ImU32 colour);

        GLuint MapBallTexture() const { return m_mapBall; }
        GLuint CopBadgeTexture() const { return m_copBadge; }
        bool IsOriginalBigHud() const;

        // 1:1 对齐 1999 原版 hud1.pos 左上角「LAP + 绿网格小地图」整合盒共享几何
        static void ComputeOrigMapRects(ImVec2 display, ImVec2 &boxP0, ImVec2 &boxP1, ImVec2 &mapP0, ImVec2 &mapP1);

      private:
        bool Prepare(NFSVersion version, int redlineRpm);
        void Load(NFSVersion version, int redlineRpm);
        void DrawLabel(ImDrawList &draw, std::string const &text, ImVec2 position, float scale, ImU32 colour) const;
        void DrawLabelAligned(ImDrawList &draw, std::string const &text, ImVec2 position, float fontPx, ImU32 colour,
                              int align, bool shadow = true) const;
        void Clear();
        HudLayout m_layout;
        LibOpenNFS::BitmapFont m_font;
        GLuint m_atlas{}, m_tachometer{}, m_bigTachometer{}, m_niteSpeedo{}, m_copBadge{}, m_mapBall{}, m_fontTexture{};
        int m_face{};
        NFSVersion m_version{NFSVersion::NFS_4};
        bool m_attempted{}, m_loaded{};
    };
}
