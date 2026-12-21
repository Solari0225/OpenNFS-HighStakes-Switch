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
                  std::optional<RaceStanding> const &standing = {}, bool analog = false, GLuint rearView = 0,
                  bool night = false);
        std::optional<HudRectangle> RearViewRectangle(NFSVersion version, int redlineRpm);
        void DrawField(std::span<RaceFieldEntry const> field);
        void DrawDamageGauge(float overallDamage, std::array<float, 6> const &zones);
        void DrawPursuitHud(PursuitHudState const &pursuit, BaseCamera const &camera, float totalTime);
        void DrawMenuText(ImDrawList &draw, std::string const &text, ImVec2 centre, float scale, ImU32 colour);

      private:
        bool Prepare(NFSVersion version, int redlineRpm);
        void Load(NFSVersion version, int redlineRpm);
        void DrawLabel(ImDrawList &draw, std::string const &text, ImVec2 position, float scale, ImU32 colour) const;
        void Clear();
        HudLayout m_layout;
        LibOpenNFS::BitmapFont m_font;
        GLuint m_atlas{}, m_tachometer{}, m_niteSpeedo{}, m_copBadge{}, m_fontTexture{};
        int m_face{};
        NFSVersion m_version{NFSVersion::NFS_4};
        bool m_attempted{}, m_loaded{};
    };
}
