#include "RaceHudRenderer.h"
#include "../Config.h"
#include "../UI/HudGauges.h"
#include "../Util/Localization.h"
#include <Shared/FFN/BitmapFontReader.h>
#include <Shared/FSH/FshArchive.h>
#include <algorithm>
#include <cmath>
#include <format>

namespace OpenNFS {
    namespace {
        GLuint Upload(int width, int height, std::vector<uint8_t> const &pixels) {
            GLuint texture{};
            GLint previous{};
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, previous);
            return texture;
        }

        // 1999 原版 NFS4 HUD 圆角双线青框深黑玻璃面板（与原版实机图 1:1 一致）
        void DrawOrigBox(ImDrawList &draw, ImVec2 p0, ImVec2 p1, float scale,
                         ImU32 borderCol = IM_COL32(72, 202, 196, 246),
                         ImU32 bgCol = IM_COL32(2, 4, 9, 222)) {
            float const rad = 5.5f * scale;
            draw.AddRectFilled(p0, p1, bgCol, rad);
            draw.AddRect({p0.x - 0.8f * scale, p0.y - 0.8f * scale}, {p1.x + 0.8f * scale, p1.y + 0.8f * scale},
                         IM_COL32(0, 0, 0, 238), rad + 0.8f * scale, 0, 2.3f * scale);
            draw.AddRect(p0, p1, borderCol, rad, 0, 1.55f * scale);
            draw.AddRect({p0.x + 1.35f * scale, p0.y + 1.35f * scale}, {p1.x - 1.35f * scale, p1.y - 1.35f * scale},
                         IM_COL32(16, 68, 72, 145), std::max(1.f, rad - 1.35f * scale), 0, 0.9f * scale);
        }

        // 在透明大表盘后铺垫柔光暗圆托盘，保证白天雪地与夜色隧道皆锐利通透，杜绝黑方框
        void DrawSoftDialBackdrop(ImDrawList &draw, ImVec2 center, float radius) {
            draw.AddCircleFilled(center, radius * 1.03f, IM_COL32(0, 2, 6, 48), 40);
            draw.AddCircleFilled(center, radius * 0.95f, IM_COL32(0, 2, 6, 92), 40);
            draw.AddCircleFilled(center, radius * 0.84f, IM_COL32(0, 2, 6, 138), 36);
            draw.AddCircleFilled(center, radius * 0.68f, IM_COL32(0, 2, 6, 165), 32);
        }

        // 1999 原版双层红光锥形表针（柔和暗红辉光 + 亮红锐尖，与原版实机针型 1:1 吻合）
        void DrawGlowingNeedle(ImDrawList &draw, HudGauges::GaugeNeedle const &glowN,
                               HudGauges::GaugeNeedle const &mainN, ImVec2 hub, float hubR) {
            draw.AddTriangleFilled({glowN[0].x, glowN[0].y}, {glowN[1].x, glowN[1].y},
                                   {glowN[2].x, glowN[2].y}, IM_COL32(185, 18, 10, 128));
            draw.AddTriangleFilled({mainN[0].x, mainN[0].y}, {mainN[1].x, mainN[1].y},
                                   {mainN[2].x, mainN[2].y}, IM_COL32(252, 34, 18, 255));
            draw.AddCircleFilled(hub, hubR * 0.90f, IM_COL32(180, 22, 14, 215), 14);
        }

        // 将暗色车漆提亮为纯黑 HUD 底板上清晰易读的原版车手配色
        ImU32 BrightenRacerInk(glm::vec3 const &c, int idx) {
            float r = c.r, g = c.g, b = c.b;
            float const lum = 0.299f * r + 0.587f * g + 0.114f * b;
            if (lum < 0.44f) {
                static constexpr ImU32 kFallbackPalette[6] = {
                    IM_COL32(238, 202, 52, 255),  // 亮金黄 (Scream)
                    IM_COL32(72, 132, 252, 255),  // 原版亮蓝 (Sleepy)
                    IM_COL32(242, 182, 58, 255),  // 琥珀橙 (Bogey)
                    IM_COL32(244, 246, 250, 255), // 纯白 (Ace)
                    IM_COL32(115, 228, 160, 255), // 碧绿
                    IM_COL32(244, 132, 88, 255)   // 珊瑚橙
                };
                return kFallbackPalette[idx % 6];
            }
            float const boost = lum < 0.62f ? (0.68f / std::max(lum, 0.18f)) : 1.0f;
            r = std::clamp(r * boost, 0.24f, 1.f);
            g = std::clamp(g * boost, 0.26f, 1.f);
            b = std::clamp(b * boost, 0.28f, 1.f);
            return ImGui::ColorConvertFloat4ToU32({r, g, b, 1.f});
        }
    } // namespace

    bool RaceHudRenderer::IsOriginalBigHud() const {
        return m_version == NFSVersion::NFS_4 && Config::get().display.hudLayout == 1;
    }

    void RaceHudRenderer::ComputeOrigMapRects(ImVec2 display, ImVec2 &boxP0, ImVec2 &boxP1, ImVec2 &mapP0, ImVec2 &mapP1) {
        float const scale = std::min(display.x / 640.f, display.y / 480.f);
        boxP0 = {4.f * scale, 4.f * scale};
        boxP1 = {boxP0.x + 96.f * scale, boxP0.y + 136.f * scale};
        mapP0 = {boxP0.x + 3.5f * scale, boxP0.y + 24.f * scale};
        mapP1 = {boxP1.x - 3.5f * scale, boxP1.y - 3.5f * scale};
    }

    RaceHudRenderer::~RaceHudRenderer() { Clear(); }

    void RaceHudRenderer::Clear() {
        glDeleteTextures(1, &m_atlas);
        glDeleteTextures(1, &m_tachometer);
        glDeleteTextures(1, &m_bigTachometer);
        glDeleteTextures(1, &m_niteSpeedo);
        glDeleteTextures(1, &m_copBadge);
        glDeleteTextures(1, &m_mapBall);
        glDeleteTextures(1, &m_fontTexture);
        m_atlas = m_tachometer = m_bigTachometer = m_niteSpeedo = m_copBadge = m_mapBall = m_fontTexture = 0;
        m_loaded = false;
    }

    void RaceHudRenderer::Load(NFSVersion version, int redlineRpm) {
        Clear();
        m_attempted = true;
        m_version = version;
        bool const highStakes = version == NFSVersion::NFS_4;
        m_face = HudGauges::TachometerFace(redlineRpm);
        auto const directory = std::filesystem::path(RESOURCE_PATH) / (highStakes ? "NFS_4/data/gameart" : "NFS_3/gamedata/dashhud");
        m_layout = HudLayout::Load(directory / (highStakes ? "hud0.pos" : "edef.pos"), version);
        LibOpenNFS::Shared::FshArchive archive;
        if (!archive.Load((directory / (highStakes ? "hud98.qfs" : "hud98.fsh")).string())) throw std::runtime_error(archive.LastError());
        auto const *atlas = archive.GetTexture("4444");
        auto const *tachometer = archive.GetTexture(std::to_string(m_face) + "H");
        if (!atlas || !tachometer) throw std::runtime_error("Missing original gauge texture");
        m_font = LibOpenNFS::Shared::LoadBitmapFont((directory / (highStakes ? "640s.ffn" : "cp16bi.ffn")).string());
        std::vector<uint8_t> fontPixels(m_font.coverage.size() * 4, 255);
        for (size_t i = 0; i < m_font.coverage.size(); ++i) fontPixels[i * 4 + 3] = m_font.coverage[i];
        auto atlasRgba = atlas->ToRGBA();
        if (highStakes && atlas->Width() == 256 && atlas->Height() == 256) {
            // 原版 4444 图集右下角 (97..146, 228..250) 的 4 个车损部位剪影图标转为白底+原Alpha 供图标模式着色
            for (int y = 228; y < 250; ++y) {
                for (int x = 97; x < 147; ++x) {
                    std::size_t const idx = (static_cast<std::size_t>(y) * 256 + static_cast<std::size_t>(x)) * 4;
                    if (atlasRgba[idx + 3] > 16) {
                        atlasRgba[idx + 0] = 255;
                        atlasRgba[idx + 1] = 255;
                        atlasRgba[idx + 2] = 255;
                    }
                }
            }
        }
        m_atlas = Upload(atlas->Width(), atlas->Height(), atlasRgba);
        m_tachometer = Upload(tachometer->Width(), tachometer->Height(), tachometer->ToRGBA());
        if (auto const *bigTach = archive.GetTexture(std::to_string(m_face) + "B")) {
            m_bigTachometer = Upload(bigTach->Width(), bigTach->Height(), bigTach->ToRGBA());
        }
        if (auto const *nite = archive.GetTexture("NITE")) {
            m_niteSpeedo = Upload(nite->Width(), nite->Height(), nite->ToRGBA());
        }
        if (auto const *cop5 = archive.GetTexture("Cop5")) {
            m_copBadge = Upload(cop5->Width(), cop5->Height(), cop5->ToRGBA());
        }
        if (auto const *ball = archive.GetTexture("1555")) {
            m_mapBall = Upload(ball->Width(), ball->Height(), ball->ToRGBA());
        }
        m_fontTexture = Upload(m_font.width, m_font.height, fontPixels);
        m_loaded = true;
        LOG(INFO) << "Loaded original " << (highStakes ? "High Stakes" : "NFS3") << " HUD instruments, tachometer face " << m_face
                  << " (bigTach=" << (m_bigTachometer != 0) << ", mapBall=" << (m_mapBall != 0) << ")";
    }

    void RaceHudRenderer::DrawLabelAligned(ImDrawList &draw, std::string const &text, ImVec2 position, float fontPx,
                                           ImU32 colour, int align, bool shadow) const {
        if (text.empty()) return;
        ImFont *font = ImGui::GetFont();
        if (!font) return;
        bool hasLetter = false;
        for (unsigned char const ch : text) {
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) { hasLetter = true; break; }
        }
        std::string translated;
        char const *cstr = text.c_str();
        if (hasLetter && Loc::IsZH()) {
            translated = Loc::TranslateUI(text);
            cstr = translated.c_str();
        }
        float const fs = std::clamp(fontPx, 10.f, 52.f);
        ImVec2 const sz = font->CalcTextSizeA(fs, FLT_MAX, 0.f, cstr);
        float x = position.x;
        if (align == 0) x -= sz.x * 0.5f;
        else if (align > 0) x -= sz.x;
        if (shadow) {
            float const off = std::max(1.f, fs * 0.06f);
            draw.AddText(font, fs, {x + off, position.y + off}, IM_COL32(0, 0, 0, 235), cstr);
        }
        draw.AddText(font, fs, {x, position.y}, colour, cstr);
    }

    void RaceHudRenderer::DrawLabel(ImDrawList &draw, std::string const &text, ImVec2 position, float scale, ImU32 colour) const {
        DrawLabelAligned(draw, text, {position.x, position.y + 0.5f * scale}, 18.5f * scale, colour, 0, false);
    }

    bool RaceHudRenderer::Prepare(NFSVersion version, int redlineRpm) {
        if (!m_attempted || m_version != version || (m_loaded && m_face != HudGauges::TachometerFace(redlineRpm))) {
            try { Load(version, redlineRpm); }
            catch (std::exception const &error) { Clear(); LOG(WARNING) << "HUD: " << error.what(); }
        }
        return m_loaded;
    }

    std::optional<HudRectangle> RaceHudRenderer::RearViewRectangle(NFSVersion version, int redlineRpm) {
        if (!Prepare(version, redlineRpm)) return {};
        if (version == NFSVersion::NFS_4 && Config::get().display.hudLayout == 1) {
            // 严格保持 1999 原版 3:1 窄长后视镜比例，杜绝 16:9 宽屏横向拉伸
            auto const display = ImGui::GetIO().DisplaySize;
            if (display.x > 1.f && display.y > 1.f) {
                float const scale = std::min(display.x / 640.f, display.y / 480.f);
                float const wPx = 196.f * scale;
                float const hPx = 64.f * scale;
                HudRectangle r{};
                r.x = (display.x - wPx) * 0.5f / display.x;
                r.y = (4.f * scale) / display.y;
                r.width = wPx / display.x;
                r.height = hPx / display.y;
                return r;
            }
        }
        auto const *rectangle = m_layout.Find(version == NFSVersion::NFS_4 ? "RearView" : "RacerRearView");
        return rectangle ? std::optional(*rectangle) : std::nullopt;
    }

    bool RaceHudRenderer::Draw(RaceTelemetry const &telemetry, NFSVersion version, bool metric,
                               std::optional<RaceStanding> const &standing, bool analog, GLuint rearView,
                               bool night, bool cornerMapVisible) {
        bool const highStakes = version == NFSVersion::NFS_4;
        if (!Prepare(version, telemetry.redlineRpm)) return false;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);

        auto clock = [](int ticks) {
            auto const hundredths = std::int64_t(std::max(ticks, 0)) * 100 / 64;
            return std::format("{}:{:02}.{:02}", hundredths / 6000, (hundredths / 100) % 60, hundredths % 100);
        };

        // =========================================================================
        // 1999 原版 NFS4 默认经典大表盘布局 (hud1.pos 1:1 像素级复刻)
        // =========================================================================
        if (highStakes && Config::get().display.hudLayout == 1) {
            constexpr ImU32 kHeaderBlue = IM_COL32(52, 98, 240, 255);
            constexpr ImU32 kBrightWhite = IM_COL32(244, 246, 250, 255);
            constexpr ImU32 kDimWhite = IM_COL32(168, 174, 184, 245);

            // 1. 左上角整合盒：LAP 顶栏 + 绿网格小地图容器
            ImVec2 mapBox0, mapBox1, mapInner0, mapInner1;
            ComputeOrigMapRects(display, mapBox0, mapBox1, mapInner0, mapInner1);
            if (!cornerMapVisible) {
                mapBox1.y = mapBox0.y + 26.f * scale;
            }
            DrawOrigBox(draw, mapBox0, mapBox1, scale);
            if (standing) {
                DrawLabelAligned(draw, Loc::Tr("LAP", "圈数"),
                                 {mapBox0.x + 7.f * scale, mapBox0.y + 4.5f * scale},
                                 13.5f * scale, kHeaderBlue, -1);
                std::string const curLapStr = std::to_string(standing->lap);
                std::string const totLapStr = std::format("/{}", standing->lapCount);
                // 右侧上标 "/2" + 紧邻左侧大号白粗当前圈数 "2"
                float const totRight = mapBox1.x - 6.f * scale;
                DrawLabelAligned(draw, totLapStr, {totRight, mapBox0.y + 4.0f * scale},
                                 12.0f * scale, kDimWhite, +1);
                ImFont *font = ImGui::GetFont();
                float const totW = font ? font->CalcTextSizeA(std::clamp(12.0f * scale, 10.f, 52.f), FLT_MAX, 0.f, totLapStr.c_str()).x : 14.f * scale;
                DrawLabelAligned(draw, curLapStr, {totRight - totW - 1.5f * scale, mapBox0.y + 0.5f * scale},
                                 21.5f * scale, kBrightWhite, +1);
            }

            // 2. 左上角第 2 盒（紧邻小地图右侧）：TIME 时间盒
            ImVec2 const time0{mapBox1.x + 4.f * scale, mapBox0.y};
            ImVec2 const time1{time0.x + 90.f * scale, time0.y + 82.f * scale};
            DrawOrigBox(draw, time0, time1, scale);
            float const timeCx = (time0.x + time1.x) * 0.5f;
            DrawLabelAligned(draw, (standing && standing->finished) ? Loc::Tr("FINISH", "完赛") : Loc::Tr("TIME", "用时"),
                             {timeCx, time0.y + 4.5f * scale}, 13.5f * scale, kHeaderBlue, 0);
            if (standing) {
                std::string const mainClock = clock(standing->finished ? standing->elapsedTicks : standing->currentLapTicks);
                std::string const subClock = standing->bestLapTicks ? clock(*standing->bestLapTicks)
                                           : (standing->lastLapTicks ? clock(*standing->lastLapTicks) : "--:--.--");
                DrawLabelAligned(draw, mainClock, {timeCx, time0.y + 28.f * scale}, 16.5f * scale, kBrightWhite, 0);
                DrawLabelAligned(draw, subClock, {timeCx, time0.y + 56.f * scale}, 14.0f * scale, kDimWhite, 0);
            }

            // 3. 顶居中后视镜（3:1 经典比例 + 同款青绿圆角框）
            if (rearView) {
                if (auto rectangle = RearViewRectangle(version, telemetry.redlineRpm)) {
                    ImVec2 const r0{rectangle->x * display.x, rectangle->y * display.y};
                    ImVec2 const r1{(rectangle->x + rectangle->width) * display.x, (rectangle->y + rectangle->height) * display.y};
                    draw.AddImage(rearView, r0, r1, {1, 1}, {0, 0});
                    draw.AddRect({r0.x - 1.f * scale, r0.y - 1.f * scale}, {r1.x + 1.f * scale, r1.y + 1.f * scale},
                                 IM_COL32(0, 0, 0, 235), 3.f * scale, 0, 2.2f * scale);
                    draw.AddRect(r0, r1, IM_COL32(72, 202, 196, 245), 2.5f * scale, 0, 1.45f * scale);
                }
            }

            // 4. 右下角仪表盘：默认原版双透明叠加大圆盘 (400B..900B 大转速表 + 4444 双单位大速度表 + 夹角档位)
            std::string const gearStr = !telemetry.hasPowertrain ? "-" :
                telemetry.gear < 0 ? "R" : telemetry.gear == 0 ? "N" : std::to_string(telemetry.gear);

            if (analog) {
                // 4a. 大速度表（严格 98.5:88.5 原比例，贴右下角）
                float const spW = 108.f * scale;
                float const spH = spW * (88.5f / 98.5f);
                ImVec2 const sp1{display.x - 5.f * scale, display.y - 2.f * scale};
                ImVec2 const sp0{sp1.x - spW, sp1.y - spH};
                ImVec2 const spHub{sp0.x + spW * 0.5025f, sp0.y + spH * 0.5480f};
                DrawSoftDialBackdrop(draw, spHub, spW * 0.51f);
                draw.AddImage(m_atlas, sp0, sp1,
                              {156.5f / 256.f, 72.5f / 256.f}, {255.0f / 256.f, 161.0f / 256.f},
                              night ? IM_COL32(235, 250, 255, 255) : IM_COL32(255, 255, 255, 255));
                {
                    auto const glowN = HudGauges::HighStakesBigNeedle(HudGauges::GaugeKind::Speedometer,
                                                                      telemetry.speedMetresPerSecond, sp0.x, sp0.y, sp1.x, sp1.y, 1.55f);
                    auto const mainN = HudGauges::HighStakesBigNeedle(HudGauges::GaugeKind::Speedometer,
                                                                      telemetry.speedMetresPerSecond, sp0.x, sp0.y, sp1.x, sp1.y, 0.90f);
                    DrawGlowingNeedle(draw, glowN, mainN, spHub, 2.5f * scale);
                }

                // 4b. 大转速表（严格 80:72 原比例，叠在大速度表正上方微微偏左，与原版图 1:1 吻合）
                float const tcW = 87.f * scale;
                float const tcH = tcW * (72.f / 80.f);
                ImVec2 const tc1{display.x - 8.f * scale, sp0.y - 1.f * scale};
                ImVec2 const tc0{tc1.x - tcW, tc1.y - tcH};
                ImVec2 const tcHub{tc0.x + tcW * 0.5000f, tc0.y + tcH * 0.5556f};
                DrawSoftDialBackdrop(draw, tcHub, tcW * 0.51f);
                if (m_bigTachometer) {
                    draw.AddImage(m_bigTachometer, tc0, tc1,
                                  {0.5f / 80.f, 0.5f / 72.f}, {79.5f / 80.f, 71.5f / 72.f});
                } else {
                    draw.AddImage(m_tachometer, tc0, tc1, {0.f, 0.f}, {0.5f, 1.f});
                }
                if (telemetry.hasPowertrain) {
                    float const rpmClamped = static_cast<float>(std::clamp(telemetry.rpm, 0, std::max(telemetry.redlineRpm, 9000)));
                    auto const glowN = HudGauges::HighStakesBigNeedle(HudGauges::GaugeKind::Tachometer,
                                                                      rpmClamped, tc0.x, tc0.y, tc1.x, tc1.y, 1.55f);
                    auto const mainN = HudGauges::HighStakesBigNeedle(HudGauges::GaugeKind::Tachometer,
                                                                      rpmClamped, tc0.x, tc0.y, tc1.x, tc1.y, 0.90f);
                    DrawGlowingNeedle(draw, glowN, mainN, tcHub, 2.2f * scale);
                }

                // 4c. 两表右侧夹角处的原版白色粗体档位数字（如 "3" / "N" / "R"）
                ImVec2 const gearC{tc1.x - 4.f * scale, tc1.y - 3.f * scale};
                draw.AddCircleFilled(gearC, 10.0f * scale, IM_COL32(2, 4, 8, 215), 20);
                DrawLabelAligned(draw, gearStr, {gearC.x, gearC.y - 7.5f * scale}, 15.0f * scale, kBrightWhite, 0);
            } else {
                // 数字仪表模式：同款圆角青框黑底整齐贴右下角
                float const boxW = 86.f * scale;
                float const boxH = 66.f * scale;
                ImVec2 const sp1{display.x - 4.f * scale, display.y - 4.f * scale};
                ImVec2 const sp0{sp1.x - boxW, sp1.y - boxH};
                ImVec2 const tc1{sp0.x - 4.f * scale, sp1.y};
                ImVec2 const tc0{tc1.x - boxW, tc1.y - boxH};
                DrawOrigBox(draw, sp0, sp1, scale);
                DrawOrigBox(draw, tc0, tc1, scale);
                DrawLabelAligned(draw, metric ? "KPH" : "MPH", {(sp0.x + sp1.x) * 0.5f, sp0.y + 4.f * scale}, 12.5f * scale, kHeaderBlue, 0);
                DrawLabelAligned(draw, std::to_string(std::lround(telemetry.speedMetresPerSecond * (metric ? 3.6f : 2.2369f))),
                                 {(sp0.x + sp1.x) * 0.5f, sp0.y + 24.f * scale}, 24.f * scale, kBrightWhite, 0);
                DrawLabelAligned(draw, "RPM X1000", {(tc0.x + tc1.x) * 0.5f, tc0.y + 4.f * scale}, 11.5f * scale, kHeaderBlue, 0);
                DrawLabelAligned(draw, telemetry.hasPowertrain ? std::format("{:.1f}", telemetry.rpm / 1000.f) : "--",
                                 {(tc0.x + tc1.x) * 0.5f, tc0.y + 21.f * scale}, 19.f * scale, kBrightWhite, 0);
                DrawLabelAligned(draw, Loc::Tr("GEAR ", "档位 ") + gearStr,
                                 {(tc0.x + tc1.x) * 0.5f, tc0.y + 45.f * scale}, 12.5f * scale, kDimWhite, 0);
            }
            return true;
        }

        // =========================================================================
        // 兼容路径：NFS3 原版 HUD 与 NFS4 顶部双小表盘布局 (hud0.pos)
        // =========================================================================
        auto label = [&](std::string const &text, ImVec2 position, float size = 1.f) {
            DrawLabelAligned(draw, text, position, 18.5f * scale * size, IM_COL32(238, 240, 246, 255), 0, true);
        };
        auto at = [&](char const *name, std::string const &text, float size = 1.f) {
            if (auto const *rectangle = m_layout.Find(name))
                label(text, {(rectangle->x + rectangle->width * .5f) * display.x, rectangle->y * display.y}, size);
        };
        if (!highStakes) {
            float const bottom = display.y * (49.f / 480.f);
            draw.AddRectFilledMultiColor({0, 0}, {display.x, bottom}, IM_COL32(24, 28, 76, 190), IM_COL32(24, 28, 76, 190),
                                         IM_COL32(10, 4, 38, 215), IM_COL32(10, 4, 38, 215));
            draw.AddLine({0, bottom}, {display.x, bottom}, IM_COL32(156, 164, 192, 160), scale);
            if (standing) {
                at("RacerTime", clock(standing->elapsedTicks), .85f);
                at("RacerLapCounter", std::format("{}/{} Laps", standing->lap, standing->lapCount), .8f);
                at("RacerSplitTime", standing->lastLapTicks ? clock(*standing->lastLapTicks) : "--:--.--", .85f);
                if (standing->position > 0) {
                    int const position = standing->position;
                    std::string const suffix = position % 100 >= 11 && position % 100 <= 13 ? "th" :
                        position % 10 == 1 ? "st" : position % 10 == 2 ? "nd" : position % 10 == 3 ? "rd" : "th";
                    at("RacerPosition", std::format("{}{} of {}", position, suffix, standing->fieldSize), .8f);
                }
            }
        }
        if (highStakes) {
            for (char const *name : {"Times", "Speedometer", "Tachometer"}) {
                if (analog && std::string_view(name) != "Times") continue;
                if (auto const *rectangle = m_layout.Find(name))
                    DrawOrigBox(draw, {rectangle->x * display.x, rectangle->y * display.y},
                                {(rectangle->x + rectangle->width) * display.x, (rectangle->y + rectangle->height) * display.y}, scale);
            }
        }
        if (!analog) {
            auto const *speed = m_layout.Find(highStakes ? "Speedometer" : "RacerDigitalSpeedometer");
            auto const *rpm = m_layout.Find(highStakes ? "Tachometer" : "RacerDigitalTachometer");
            float const size = highStakes ? .8f : 1.f;
            if (speed) {
                float const x = (speed->x + speed->width * .5f) * display.x, y = speed->y * display.y;
                if (highStakes) {
                    DrawLabelAligned(draw, metric ? "KPH" : "MPH", {x, y + 3.f * scale}, 12.f * scale, IM_COL32(52, 98, 240, 255), 0);
                    label(std::to_string(std::lround(telemetry.speedMetresPerSecond * (metric ? 3.6f : 2.2369f))),
                          {x, y + 24 * scale}, size);
                } else label(std::format("{} {}", std::lround(telemetry.speedMetresPerSecond * (metric ? 3.6f : 2.2369f)),
                                  metric ? "KPH" : "MPH"), {x, y}, size);
                std::string const gear = !telemetry.hasPowertrain ? "--" : telemetry.gear < 0 ? "R" :
                    telemetry.gear == 0 ? "N" : std::to_string(telemetry.gear);
                if (!highStakes) label("GEAR " + gear, {x, y + 23 * scale}, size * .75f);
            }
            if (rpm) {
                float const x = (rpm->x + rpm->width * .5f) * display.x, y = rpm->y * display.y;
                if (highStakes) {
                    DrawLabelAligned(draw, "RPM X1000", {x, y + 3.f * scale}, 11.5f * scale, IM_COL32(52, 98, 240, 255), 0);
                    label(telemetry.hasPowertrain ? std::format("{:.1f}", telemetry.rpm / 1000.f) : "--", {x, y + 24 * scale}, size);
                    std::string const gear = !telemetry.hasPowertrain ? "--" : telemetry.gear < 0 ? "R" :
                        telemetry.gear == 0 ? "N" : std::to_string(telemetry.gear);
                    label("GEAR " + gear, {x, y + 53 * scale}, size * .7f);
                } else {
                    label(telemetry.hasPowertrain ? std::format("{:.1f} RPM", telemetry.rpm / 1000.f) : "-- RPM", {x, y}, size);
                    label("X1000", {x, y + 23 * scale}, size * .75f);
                }
            }
        }
        if (analog) for (bool tachometer : {false, true}) {
            auto const *rectangle = m_layout.Find(highStakes ? (tachometer ? "Tachometer" : "Speedometer") :
                                                  (tachometer ? "RacerAnalogTachometer" : "RacerAnalogSpeedometer"));
            if (!rectangle) continue;
            ImVec2 const centre{(rectangle->x + rectangle->width * .5f) * display.x,
                                (rectangle->y + rectangle->height * .5f) * display.y};
            ImVec2 const start{centre.x - 32.f * scale, centre.y - 32.f * scale};
            ImVec2 const end{centre.x + 32.f * scale, centre.y + 32.f * scale};
            if (tachometer) {
                bool const useNightDial = highStakes && night;
                draw.AddImage(m_tachometer, start, end, {useNightDial ? 0.5f : 0.f, 0.f}, {useNightDial ? 1.f : 0.5f, 1.f});
            } else if (highStakes && night && m_niteSpeedo) {
                float const top = metric ? 0.5f : 0.f;
                draw.AddImage(m_niteSpeedo, start, end, {0.5f / 64.f, top + 0.5f / 128.f}, {63.5f / 64.f, top + 63.5f / 128.f});
            } else {
                float const top = metric ? .25f : 0.f;
                draw.AddImage(m_atlas, start, end, {.5f / 256.f, top + .5f / 256.f},
                              {63.5f / 256.f, top + 63.5f / 256.f});
            }
            if (!tachometer || telemetry.hasPowertrain) {
                auto const kind = tachometer ? HudGauges::GaugeKind::Tachometer : HudGauges::GaugeKind::Speedometer;
                float const reading = tachometer ? float(std::clamp(telemetry.rpm, 0, telemetry.redlineRpm)) : telemetry.speedMetresPerSecond;
                auto const needle = highStakes ? HudGauges::HighStakesNeedle(kind, reading, start.x, start.y, end.x, end.y) :
                                                HudGauges::HotPursuitNeedle(kind, reading, start.x, start.y, end.x, end.y);
                draw.AddTriangleFilled({needle[0].x, needle[0].y - 1}, {needle[1].x, needle[1].y - 1},
                                       {needle[2].x, needle[2].y - 1}, IM_COL32(32, 32, 32, 255));
                draw.AddTriangleFilled({needle[0].x, needle[0].y}, {needle[1].x, needle[1].y},
                                       {needle[2].x, needle[2].y}, IM_COL32(255, 0, 0, 255));
            }
            std::string const valStr = tachometer ? (telemetry.hasPowertrain ?
                (telemetry.gear < 0 ? "R" : telemetry.gear == 0 ? "N" : std::to_string(telemetry.gear)) : "--") :
                std::to_string(std::lround(telemetry.speedMetresPerSecond * (metric ? 3.6f : 2.2369f)));
            DrawLabelAligned(draw, valStr, {centre.x, end.y + 2 * scale}, 16.f * scale, IM_COL32(240, 240, 240, 255), 0);
        }
        if (standing && highStakes) {
            if (auto const *times = m_layout.Find("Times")) {
                float const x = (times->x + times->width * .5f) * display.x;
                float const y = times->y * display.y;
                DrawLabelAligned(draw, standing->finished ? "FINISH" : "TIME", {x, y + 3.f * scale}, 12.f * scale, IM_COL32(52, 98, 240, 255), 0);
                label(clock(standing->finished ? standing->elapsedTicks : standing->currentLapTicks), {x, y + 24 * scale}, .7f);
                label(standing->bestLapTicks ? clock(*standing->bestLapTicks) : "--:--.--", {x, y + 51 * scale}, .62f);
            }
            if (auto const *laps = m_layout.Find("Laps")) {
                ImVec2 const p0{laps->x * display.x, laps->y * display.y};
                ImVec2 const p1{(laps->x + laps->width) * display.x, std::min(display.y - scale, (laps->y + laps->height) * display.y)};
                DrawOrigBox(draw, p0, p1, scale);
                DrawLabelAligned(draw, Loc::Tr("LAP", "圈数"), {p0.x + 8.f * scale, p0.y + 4.f * scale}, 12.f * scale, IM_COL32(52, 98, 240, 255), -1);
                DrawLabelAligned(draw, std::format("{}/{}", standing->lap, standing->lapCount), {p1.x - 8.f * scale, p0.y + 3.f * scale}, 13.f * scale, IM_COL32(242, 245, 250, 255), +1);
            }
        }
        if (rearView) {
            if (auto rectangle = RearViewRectangle(version, telemetry.redlineRpm)) {
                ImVec2 const start{rectangle->x * display.x, rectangle->y * display.y};
                ImVec2 const end{(rectangle->x + rectangle->width) * display.x, (rectangle->y + rectangle->height) * display.y};
                draw.AddImage(rearView, start, end, {1, 1}, {0, 0});
                draw.AddRect(start, end, IM_COL32(72, 202, 196, 245), 2.f * scale, 0, 1.4f * scale);
            }
        }
        return true;
    }

    void RaceHudRenderer::DrawMenuText(ImDrawList &draw, std::string const &text, ImVec2 centre, float scale, ImU32 colour) {
        std::string const loc = Loc::TranslateUI(text);
        ImFont *font = ImGui::GetFont();
        if (!font) return;
        float const fontSize = std::clamp(19.5f * scale, 12.f, 44.f);
        ImVec2 const sz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, loc.c_str());
        draw.AddText(font, fontSize, {centre.x - sz.x * 0.5f + scale, centre.y + scale}, IM_COL32(0, 0, 0, 230), loc.c_str());
        draw.AddText(font, fontSize, {centre.x - sz.x * 0.5f, centre.y}, colour, loc.c_str());
    }

    void RaceHudRenderer::DrawField(std::span<RaceFieldEntry const> field, std::optional<RaceStanding> const &standing) {
        if (!m_loaded) return;
        if (field.empty() && !standing) return;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);

        // 1:1 复刻原版左下角「POSITION 1/6 + 彩色车手名与实时翠绿差时」整合单盒
        constexpr ImU32 kHeaderBlue = IM_COL32(52, 98, 240, 255);
        constexpr ImU32 kBrightWhite = IM_COL32(244, 246, 250, 255);
        constexpr ImU32 kDimWhite = IM_COL32(168, 174, 184, 245);

        float const panelW = (Loc::IsZH() ? 142.f : 136.f) * scale;
        float const headerH = 24.f * scale;
        float const rowH = 13.5f * scale;
        float const padX = 6.5f * scale;
        float const bottomPad = 5.f * scale;
        float const totalH = headerH + static_cast<float>(field.size()) * rowH + bottomPad;

        ImVec2 const p0{4.f * scale, display.y - 4.f * scale - totalH};
        ImVec2 const p1{p0.x + panelW, display.y - 4.f * scale};
        DrawOrigBox(draw, p0, p1, scale);

        // 顶栏：左侧亮蓝 POSITION / 名次，右侧大白粗体名次 + 上标灰白 /总数
        DrawLabelAligned(draw, Loc::Tr("POSITION", "名次"), {p0.x + padX, p0.y + 4.5f * scale}, 13.0f * scale, kHeaderBlue, -1);
        if (standing && standing->position > 0) {
            std::string const posStr = std::to_string(standing->position);
            std::string const totStr = std::format("/{}", standing->fieldSize);
            float const totRight = p1.x - padX;
            DrawLabelAligned(draw, totStr, {totRight, p0.y + 4.0f * scale}, 12.0f * scale, kDimWhite, +1);
            ImFont *font = ImGui::GetFont();
            float const totW = font ? font->CalcTextSizeA(std::clamp(12.0f * scale, 10.f, 52.f), FLT_MAX, 0.f, totStr.c_str()).x : 14.f * scale;
            DrawLabelAligned(draw, posStr, {totRight - totW - 1.5f * scale, p0.y + 0.5f * scale}, 21.5f * scale, kBrightWhite, +1);
        }

        // 下方车手实时差时列表（高对比度明亮配色，玩家鲜红如原版 Player1，对手高饱和提亮）
        ImFont *font = ImGui::GetFont();
        if (!font) return;
        float const fontSize = std::clamp(11.6f * scale, 11.f, 30.f);
        float rowY = p0.y + headerH + 0.5f * scale;
        int aiIdx = 0;
        for (auto const &racer : field) {
            ImU32 const nameCol = racer.player
                ? IM_COL32(236, 48, 38, 255)
                : BrightenRacerInk({racer.colour[0], racer.colour[1], racer.colour[2]}, aiIdx++);

            std::string translated;
            char const *nameStr = racer.name.c_str();
            if (Loc::IsZH()) {
                translated = Loc::TranslateUI(racer.name);
                nameStr = translated.c_str();
            }

            std::string gap = "----------";
            if (!racer.player && racer.gapSeconds) {
                auto const hundredths = static_cast<unsigned>(std::lround(std::min(std::abs(*racer.gapSeconds), 5999.99) * 100.));
                gap = std::format("{}{}:{:02}.{:02}", *racer.gapSeconds < 0 ? "-" : "+",
                                  hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
            }
            ImU32 const gapCol = racer.player ? IM_COL32(238, 240, 244, 255)
                : (racer.gapSeconds && *racer.gapSeconds < 0 ? IM_COL32(238, 52, 42, 255) : IM_COL32(52, 206, 56, 255));

            float const gapW = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, gap.c_str()).x;
            float const gapX = p1.x - padX - gapW;
            float const nameClipR = std::max(p0.x + padX + 20.f * scale, gapX - 4.f * scale);

            draw.PushClipRect({p0.x + padX, rowY - 1.f * scale}, {nameClipR, rowY + rowH}, true);
            draw.AddText(font, fontSize, {p0.x + padX + 1.f, rowY + 1.f}, IM_COL32(0, 0, 0, 235), nameStr);
            draw.AddText(font, fontSize, {p0.x + padX, rowY}, nameCol, nameStr);
            draw.PopClipRect();

            draw.AddText(font, fontSize, {gapX + 1.f, rowY + 1.f}, IM_COL32(0, 0, 0, 235), gap.c_str());
            draw.AddText(font, fontSize, {gapX, rowY}, gapCol, gap.c_str());
            rowY += rowH;
        }
    }

    void RaceHudRenderer::DrawDamageGauge(float const overallDamage, std::array<float, 6> const &zones) {
        if (!m_loaded) return;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);

        // 右上角与左上 TIME 盒完全等高齐平的圆角青框黑底面板 (宽 132*s × 高 82*s)
        float const w = 132.f * scale;
        float const h = 82.f * scale;
        ImVec2 const p0{display.x - 4.f * scale - w, 4.f * scale};
        ImVec2 const p1{display.x - 4.f * scale, 4.f * scale + h};
        DrawOrigBox(draw, p0, p1, scale);

        bool const damageOn = Config::get().race.damageEnabled;
        int const upgLvl = Config::get().race.playerUpgradeLevel;

        float const frontD = std::max(zones[0], zones[1]);
        float const midD = std::max(zones[2], zones[3]);
        float const rearD = std::max(zones[4], zones[5]);
        std::array<float, 4> const partDmg{
            damageOn ? std::clamp(frontD * 0.95f + overallDamage * 0.15f, 0.f, 1.f) : 0.f,
            damageOn ? std::clamp(frontD * 0.65f + midD * 0.45f, 0.f, 1.f) : 0.f,
            damageOn ? std::clamp(overallDamage, 0.f, 1.f) : 0.f,
            damageOn ? std::clamp(midD * 0.55f + rearD * 0.55f, 0.f, 1.f) : 0.f
        };

        if (Config::get().display.damageHudStyle == 0) {
            // 1:1 复刻原版 damb 经典四行条形进度条：Engine / Steering / Body / Suspension
            // 上方浅灰白标签，下方紧贴深宝石蓝金属渐变底槽 + 受损亮红橙热力填充条
            char const *labels[4] = {
                Loc::Tr("Engine", "引擎"),
                Loc::Tr("Steering", "转向"),
                Loc::Tr("Body", "车身"),
                Loc::Tr("Suspension", "悬挂")
            };
            float const padX = 7.f * scale;
            float const topY = p0.y + 4.f * scale;
            float const rowStep = (h - 8.f * scale) / 4.f;
            float const barH = 4.6f * scale;
            float const barW = w - padX * 2.f;

            for (int i = 0; i < 4; ++i) {
                float const y = topY + static_cast<float>(i) * rowStep;
                DrawLabelAligned(draw, labels[i], {p0.x + padX, y - 0.5f * scale}, 11.4f * scale, IM_COL32(204, 210, 220, 255), -1);
                ImVec2 const b0{p0.x + padX, y + 11.8f * scale};
                ImVec2 const b1{b0.x + barW, b0.y + barH};
                // 原版深宝石蓝立体底槽
                draw.AddRectFilledMultiColor(b0, b1,
                                             IM_COL32(24, 52, 186, 240), IM_COL32(24, 52, 186, 240),
                                             IM_COL32(8, 16, 96, 240), IM_COL32(8, 16, 96, 240));
                if (partDmg[i] > 0.005f) {
                    float const fillW = std::max(2.f * scale, barW * partDmg[i]);
                    ImVec2 const f1{b0.x + fillW, b1.y};
                    draw.AddRectFilledMultiColor(b0, f1,
                                                 IM_COL32(244, 96, 30, 255), IM_COL32(232, 68, 22, 255),
                                                 IM_COL32(148, 20, 12, 255), IM_COL32(128, 14, 10, 255));
                }
                draw.AddRect(b0, b1, IM_COL32(0, 0, 0, 185), 0.f, 0, 0.7f * scale);
            }

            if (!damageOn) {
                DrawLabelAligned(draw, Loc::Tr("OFF", "无车损"), {p1.x - padX, topY}, 10.2f * scale, IM_COL32(95, 226, 168, 245), +1);
            } else if (upgLvl > 0) {
                DrawLabelAligned(draw, std::format("LV.{}", upgLvl), {p1.x - padX, topY}, 10.2f * scale, IM_COL32(255, 224, 102, 245), +1);
            }
        } else {
            // 原版可选样式 dami：4444 图集 4 个原版车损图标 + 百分比
            float const hdrH = 15.f * scale;
            std::string const title = !damageOn
                ? Loc::Tr("DAMAGE OFF", "车损: 关")
                : (upgLvl > 0 ? std::format("{} LV.{}", Loc::Tr("DAMAGE %", "车损 %"), upgLvl) : Loc::Tr("DAMAGE %", "车损 %"));
            DrawLabelAligned(draw, title, {(p0.x + p1.x) * 0.5f, p0.y + 3.f * scale}, 11.5f * scale,
                             damageOn ? IM_COL32(52, 98, 240, 255) : IM_COL32(95, 226, 168, 255), 0);
            auto partColor = [](float v) -> ImU32 {
                if (v < 0.20f) return IM_COL32(80, 235, 130, 250);
                if (v < 0.50f) return IM_COL32(250, 220, 52, 255);
                if (v < 0.78f) return IM_COL32(252, 130, 32, 255);
                return IM_COL32(245, 42, 42, 255);
            };
            struct IconUv { float u0, v0, u1, v1, aspect; };
            constexpr IconUv kPartUvs[4] = {
                { 98.f / 256.f, 229.f / 256.f, 110.f / 256.f, 249.f / 256.f, 12.f / 20.f},
                {112.f / 256.f, 229.f / 256.f, 123.f / 256.f, 249.f / 256.f, 11.f / 20.f},
                {124.f / 256.f, 229.f / 256.f, 136.f / 256.f, 249.f / 256.f, 12.f / 20.f},
                {138.f / 256.f, 229.f / 256.f, 146.f / 256.f, 249.f / 256.f,  8.f / 20.f},
            };
            float const bodyTop = p0.y + hdrH + 5.f * scale;
            float const iconH = std::max(18.f * scale, (h - hdrH) * 0.45f);
            float const slotW = w / 4.f;
            for (int i = 0; i < 4; ++i) {
                float const cx = p0.x + slotW * (static_cast<float>(i) + 0.5f);
                float const iconW = iconH * kPartUvs[i].aspect * 1.15f;
                ImU32 const tint = partColor(partDmg[i]);
                if (m_atlas) {
                    ImVec2 const i0{cx - iconW * 0.5f, bodyTop};
                    ImVec2 const i1{cx + iconW * 0.5f, bodyTop + iconH};
                    draw.AddImage(m_atlas, i0, i1, {kPartUvs[i].u0, kPartUvs[i].v0}, {kPartUvs[i].u1, kPartUvs[i].v1}, tint);
                }
                DrawLabelAligned(draw, std::to_string(static_cast<int>(std::lround(partDmg[i] * 100.f))),
                                 {cx, bodyTop + iconH + 4.f * scale}, 11.f * scale, tint, 0);
            }
        }

        // 1v1 孤注一掷赌车赛提示横幅（紧贴后视镜下方）
        if (Config::get().race.isHighStakes && !Config::get().race.hotPursuit) {
            float const bw = 248.f * scale;
            float const bh = 20.f * scale;
            float const bx0 = (display.x - bw) * 0.5f;
            float const by0 = 74.f * scale;
            DrawOrigBox(draw, {bx0, by0}, {bx0 + bw, by0 + bh}, scale, IM_COL32(250, 200, 60, 245), IM_COL32(42, 12, 8, 215));
            DrawLabelAligned(draw, Loc::Tr("HIGH STAKES 1v1 - PINK SLIP WAGER", "孤注一掷 1v1 赌车赛"),
                             {display.x * 0.5f, by0 + 3.5f * scale}, 11.5f * scale, IM_COL32(255, 232, 120, 255), 0);
        }
    }

    void RaceHudRenderer::DrawPursuitHud(PursuitHudState const &pursuit, BaseCamera const &camera, float const totalTime) {
        if (!m_loaded || !pursuit.active) return;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);

        glm::mat4 proj = camera.projectionMatrix;
        if (Config::get().race.mirroredTrack) {
            proj[0] = -proj[0];
        }
        glm::mat4 const vp = proj * camera.viewMatrix;
        auto project = [&](glm::vec3 const &wp, ImVec2 &out) -> bool {
            glm::vec4 const clip = vp * glm::vec4(wp, 1.0f);
            if (clip.w <= 0.15f) return false;
            glm::vec3 const ndc = glm::vec3(clip) / clip.w;
            if (ndc.z < -1.f || ndc.z > 1.f) return false;
            out.x = (ndc.x * 0.5f + 0.5f) * display.x;
            out.y = (0.5f - ndc.y * 0.5f) * display.y;
            return true;
        };

        // 0. 空中 3D 警用直升机探照灯光锥与地面追光光斑
        if (pursuit.chopperActive) {
            ImVec2 pAir, pGnd;
            if (project(pursuit.chopperWorldPos - glm::vec3(0, 0.8f, 0), pAir) &&
                project(pursuit.chopperGroundPos, pGnd)) {
                float const spread = 34.f * scale;
                draw.AddTriangleFilled(pAir, {pGnd.x - spread, pGnd.y}, {pGnd.x + spread, pGnd.y},
                                       IM_COL32(215, 245, 255, 42));
                draw.AddCircleFilled(pGnd, spread * 0.85f, IM_COL32(225, 248, 255, 48));
            }
        }

        // 1. 缺口上方悬空绿色导向标（立体 3D 钉刺带与路面绿箭头已交由 PursuitHazardRenderer 走真 3D 深度管线渲染）
        if (pursuit.hazardKind != PursuitHazardKind::None && !pursuit.beTheCop &&
            pursuit.hazardDist > 6.f && pursuit.hazardDist < 175.f) {
            ImVec2 pGap;
            if (project(pursuit.hazardGapCenterWorld + pursuit.hazardUpDir * 1.25f, pGap)) {
                draw.AddCircleFilled(pGap, 4.4f * scale, IM_COL32(45, 245, 102, 235));
                draw.AddCircle(pGap, 6.0f * scale, IM_COL32(220, 255, 230, 220), 16, 1.3f * scale);
                std::string const gapLbl = std::format("{} {}m", Loc::Tr("GAP", "缺口"),
                                                       std::max(0, static_cast<int>(std::lround(pursuit.hazardDist))));
                DrawLabelAligned(draw, gapLbl, {pGap.x, pGap.y - 16.f * scale}, 12.2f * scale, IM_COL32(78, 255, 128, 255), 0);
            }
        }

        // 2. 右上角紧贴车损框正下方的原版罚单/逮捕栏 + 钉刺带状态盒（圆角青框统一风格）
        bool const redPhase = std::fmod(totalTime, 0.28f) < 0.14f;
        bool const sirenGlow = pursuit.beTheCop ? pursuit.playerSirenOn : pursuit.inPursuit;
        ImU32 const borderCol = sirenGlow
            ? (redPhase ? IM_COL32(255, 48, 56, 248) : IM_COL32(52, 138, 255, 248))
            : IM_COL32(72, 202, 196, 245);

        float const rightW = 132.f * scale;
        float const rx0 = display.x - 4.f * scale - rightW;
        float const rx1 = display.x - 4.f * scale;
        {
            ImVec2 const tp0{rx0, 90.f * scale};
            ImVec2 const tp1{rx1, 112.f * scale};
            DrawOrigBox(draw, tp0, tp1, scale, borderCol);
            if (m_copBadge) {
                float const bsz = 16.f * scale;
                draw.AddImage(m_copBadge, {tp0.x + 5.f * scale, tp0.y + 3.f * scale},
                              {tp0.x + 5.f * scale + bsz, tp0.y + 3.f * scale + bsz});
            }
            std::string const tText = pursuit.beTheCop
                ? std::format("{} {}/{}", Loc::Tr("BUSTS", "逮捕"), pursuit.arrestsCount, pursuit.totalSpeeders)
                : std::format("{} {}/{}", Loc::Tr("TICKETS", "罚单"), pursuit.ticketsIssued, pursuit.maxTickets);
            DrawLabelAligned(draw, tText, {(tp0.x + tp1.x) * 0.5f + 7.f * scale, tp0.y + 4.5f * scale}, 12.f * scale,
                             IM_COL32(238, 245, 255, 255), 0);
        }
        if (m_atlas) {
            ImVec2 const sp0{rx1 - 74.f * scale, 116.f * scale};
            ImVec2 const sp1{rx1, 136.f * scale};
            DrawOrigBox(draw, sp0, sp1, scale);
            bool const ready = pursuit.beTheCop ? (pursuit.roadblockCooldown <= 0.1f)
                                                : (pursuit.hazardKind != PursuitHazardKind::None);
            ImU32 const spikeTint = ready ? IM_COL32(255, 232, 120, 255) : IM_COL32(130, 145, 165, 170);
            draw.AddImage(m_atlas, {sp0.x + 5.f * scale, sp0.y + 3.f * scale}, {sp1.x - 5.f * scale, sp1.y - 3.f * scale},
                          {0.f, 240.f / 256.f}, {60.f / 256.f, 1.f}, spikeTint);
        }

        // 3. 后视镜正下方原版警用雷达条（复用 4444 原版喇叭红灯雷达条 + Cop5 银星警徽）
        float const barW = pursuit.beTheCop ? 276.f * scale : 240.f * scale;
        float const barH = 21.f * scale;
        float const bx0 = (display.x - barW) * 0.5f;
        float const by0 = 72.f * scale;
        float const bx1 = bx0 + barW;
        float const by1 = by0 + barH;
        DrawOrigBox(draw, {bx0, by0}, {bx1, by1}, scale, borderCol);

        float const radW = 50.f * scale;
        if (m_atlas) {
            ImU32 const radTint = (sirenGlow && redPhase) ? IM_COL32(255, 175, 175, 255) : IM_COL32(220, 238, 255, 235);
            draw.AddImage(m_atlas, {bx0 + 4.f * scale, by0 + 2.5f * scale},
                          {bx0 + 4.f * scale + radW, by1 - 2.5f * scale},
                          {175.f / 256.f, 205.f / 256.f}, {255.f / 256.f, 224.f / 256.f}, radTint);
        }
        if (m_copBadge) {
            float const bsz = barH - 4.f * scale;
            draw.AddImage(m_copBadge, {bx1 - bsz - 4.f * scale, by0 + 2.f * scale},
                          {bx1 - 4.f * scale, by1 - 2.f * scale});
        }

        std::string radarText;
        if (pursuit.beTheCop) {
            int const sec = std::max(0, static_cast<int>(std::ceil(pursuit.patrolTimeLeft)));
            int const distM = static_cast<int>(std::lround(std::min(pursuit.targetSpeederDist, 999.f)));
            radarText = std::format("{} {}m {}KPH  {:d}:{:02d}{}",
                                    Loc::Tr("TGT", "目标"), distM, static_cast<int>(std::lround(pursuit.targetSpeederKph)),
                                    sec / 60, sec % 60, pursuit.chopperActive ? " AIR" : "");
        } else {
            int const distM = static_cast<int>(std::lround(std::min(pursuit.nearestCopDist, 999.f)));
            radarText = std::format("{} {}  {} {}m  ${}{}",
                                    Loc::Tr("HEAT", "通缉"), pursuit.heatLevel, Loc::Tr("COP", "警车"), distM,
                                    pursuit.totalFines, pursuit.chopperActive ? " AIR" : "");
        }
        float const txtCx = bx0 + radW + (barW - radW - barH) * 0.5f;
        DrawLabelAligned(draw, radarText, {txtCx, by0 + 4.f * scale}, 11.5f * scale, IM_COL32(242, 246, 255, 255), 0);

        if (pursuit.beTheCop) {
            std::string const opsHint = std::format("{} {}   {} {}   {} {}",
                                                    Loc::Tr("[UP] SIREN:", "[上]警笛:"), pursuit.playerSirenOn ? Loc::Tr("ON", "开") : Loc::Tr("OFF", "关"),
                                                    Loc::Tr("[L] BLOCK:", "[L]路障:"), pursuit.roadblockCooldown <= 0.1f ? Loc::Tr("RDY", "就绪") : std::format("{}s", int(std::ceil(pursuit.roadblockCooldown))),
                                                    Loc::Tr("[R] AIR:", "[R]直升机:"), pursuit.chopperCooldown <= 0.1f ? Loc::Tr("RDY", "就绪") : std::format("{}s", int(std::ceil(pursuit.chopperCooldown))));
            DrawLabelAligned(draw, opsHint, {display.x * 0.5f, display.y - 17.f * scale}, 10.5f * scale, IM_COL32(180, 224, 255, 235), 0);
        }

        // 4. 逮捕/被捕进度条
        if (pursuit.arrestProgress > 0.01f && !pursuit.busted) {
            float const aw = 228.f * scale;
            float const ah = 22.f * scale;
            float const ax0 = (display.x - aw) * 0.5f;
            float const ay0 = display.y * 0.72f;
            DrawOrigBox(draw, {ax0, ay0}, {ax0 + aw, ay0 + ah}, scale, IM_COL32(255, 215, 75, 250));
            ImU32 const barFill = pursuit.beTheCop ? IM_COL32(42, 142, 252, 235) : IM_COL32(236, 40, 34, 235);
            draw.AddRectFilled({ax0 + 3.f * scale, ay0 + 3.f * scale},
                               {ax0 + 3.f * scale + (aw - 6.f * scale) * pursuit.arrestProgress, ay0 + ah - 3.f * scale},
                               barFill, 3.f * scale);
            DrawLabelAligned(draw, pursuit.beTheCop ? Loc::Tr("ARRESTING SUSPECT - HOLD CLOSE!", "正在拦截嫌疑车辆 - 保持紧贴!")
                                                    : Loc::Tr("BUSTED RISK - ACCELERATE!", "被捕警告 - 立即加速逃离!"),
                             {display.x * 0.5f, ay0 + 4.f * scale}, 11.5f * scale, IM_COL32(255, 255, 255, 255), 0);
        }

        // 5. 追逐事件横幅
        if (!pursuit.bannerText.empty() && pursuit.bannerTimer > 0.f) {
            float const bw = 342.f * scale;
            float const bh = 24.f * scale;
            float const px0 = (display.x - bw) * 0.5f;
            float const py0 = by1 + 5.f * scale;
            ImU32 const bg = pursuit.busted ? IM_COL32(140, 14, 18, 228)
                           : (pursuit.bannerUrgent ? IM_COL32(108, 18, 24, 215) : IM_COL32(12, 58, 36, 215));
            DrawOrigBox(draw, {px0, py0}, {px0 + bw, py0 + bh}, scale, borderCol, bg);
            DrawLabelAligned(draw, pursuit.bannerText, {display.x * 0.5f, py0 + 4.f * scale}, 12.6f * scale, IM_COL32(255, 248, 225, 255), 0);
        }
    }
} // namespace OpenNFS
