#include "RaceHudRenderer.h"
#include "../Config.h"
#include "../UI/HudGauges.h"
#include "../Util/Localization.h"
#include <Shared/FSH/FshArchive.h>
#include <Shared/FFN/BitmapFontReader.h>
#include <algorithm>
#include <cmath>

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
    }

    RaceHudRenderer::~RaceHudRenderer() { Clear(); }

    void RaceHudRenderer::Clear() {
        glDeleteTextures(1, &m_atlas);
        glDeleteTextures(1, &m_tachometer);
        glDeleteTextures(1, &m_niteSpeedo);
        glDeleteTextures(1, &m_copBadge);
        glDeleteTextures(1, &m_fontTexture);
        m_atlas = m_tachometer = m_niteSpeedo = m_copBadge = m_fontTexture = 0;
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
            // 原版 4444 图集右下角 (97..146, 228..250) 的 4 个车损部位剪影图标为纯黑+Alpha，
            // 转为纯白+原Alpha后即可按真实损伤程度精确着色（绿→黄→橙→红），100% 保留原版轮廓！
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
        if (auto const *nite = archive.GetTexture("NITE")) {
            m_niteSpeedo = Upload(nite->Width(), nite->Height(), nite->ToRGBA());
        }
        if (auto const *cop5 = archive.GetTexture("Cop5")) {
            m_copBadge = Upload(cop5->Width(), cop5->Height(), cop5->ToRGBA());
        }
        m_fontTexture = Upload(m_font.width, m_font.height, fontPixels);
        m_loaded = true;
        LOG(INFO) << "Loaded original " << (highStakes ? "High Stakes" : "NFS3") << " HUD instruments, tachometer face " << m_face;
    }

    void RaceHudRenderer::DrawLabel(ImDrawList &draw, std::string const &text, ImVec2 position, float scale, ImU32 colour) const {
        std::string const localized = Loc::TranslateUI(text);
        if (Loc::ContainsNonAscii(localized)) {
            ImFont *font = ImGui::GetFont();
            float const fontSize = std::clamp(18.5f * scale, 11.f, 38.f);
            ImVec2 const sz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, localized.c_str());
            draw.AddText(font, fontSize, {position.x - sz.x * 0.5f, position.y + 0.5f * scale}, colour, localized.c_str());
            return;
        }
        float width{};
        for (unsigned char code : localized) {
            auto const glyph = std::find_if(m_font.glyphs.begin(), m_font.glyphs.end(), [code](auto const &g) { return g.code == code; });
            if (glyph != m_font.glyphs.end()) width += glyph->advance * scale;
        }
        position.x -= width * .5f;
        for (unsigned char code : localized) {
            auto const glyph = std::find_if(m_font.glyphs.begin(), m_font.glyphs.end(), [code](auto const &g) { return g.code == code; });
            if (glyph == m_font.glyphs.end()) continue;
            ImVec2 const start{position.x + glyph->left * scale, position.y + glyph->top * scale};
            draw.AddImage(m_fontTexture, start, {start.x + glyph->width * scale, start.y + glyph->height * scale},
                          {float(glyph->x) / m_font.width, float(glyph->y) / m_font.height},
                          {float(glyph->x + glyph->width) / m_font.width, float(glyph->y + glyph->height) / m_font.height}, colour);
            position.x += glyph->advance * scale;
        }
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
        auto const *rectangle = m_layout.Find(version == NFSVersion::NFS_4 ? "RearView" : "RacerRearView");
        return rectangle ? std::optional(*rectangle) : std::nullopt;
    }

    bool RaceHudRenderer::Draw(RaceTelemetry const &telemetry, NFSVersion version, bool metric,
                               std::optional<RaceStanding> const &standing, bool analog, GLuint rearView, bool night) {
        bool const highStakes = version == NFSVersion::NFS_4;
        if (!Prepare(version, telemetry.redlineRpm)) return false;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        // Keep the original 640x480 gauge proportions on widescreen displays.
        float const scale = std::min(display.x / 640.f, display.y / 480.f);
        auto clock = [](int ticks) {
            auto const hundredths = std::int64_t(std::max(ticks, 0)) * 100 / 64;
            return std::format("{}:{:02}.{:02}", hundredths / 6000, (hundredths / 100) % 60, hundredths % 100);
        };
        auto label = [&](std::string const &text, ImVec2 position, float size = 1.f) {
            DrawLabel(draw, text, {position.x + scale, position.y + scale}, scale * size, IM_COL32(0,0,0,220));
            DrawLabel(draw, text, position, scale * size, IM_COL32(224,224,224,255));
        };
        auto at = [&](char const *name, std::string const &text, float size = 1.f) {
            if (auto const *rectangle = m_layout.Find(name))
                label(text, {(rectangle->x + rectangle->width * .5f) * display.x, rectangle->y * display.y}, size);
        };
        if (!highStakes) {
            // The PC HUD's translucent blue strip sits behind both digital
            // instruments and optional analog dials. Keep its height at 49/480.
            float const bottom = display.y * (49.f / 480.f);
            draw.AddRectFilledMultiColor({0, 0}, {display.x, bottom}, IM_COL32(24,28,76,190), IM_COL32(24,28,76,190),
                                         IM_COL32(10,4,38,215), IM_COL32(10,4,38,215));
            draw.AddLine({0, bottom}, {display.x, bottom}, IM_COL32(156,164,192,160), scale);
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
        auto panel = [&](ImVec2 start, ImVec2 end) {
            draw.AddRectFilled(start, end, IM_COL32(8,12,22,90), 3 * scale);
            draw.AddRectFilled(start, {end.x, start.y + 13 * scale}, IM_COL32(2,0,18,235), 3 * scale);
            draw.AddRect(start, end, IM_COL32(0,190,192,255), 3 * scale, 0, scale);
        };
        if (highStakes) {
            for (char const *name : {"Times", "Speedometer", "Tachometer"}) {
                if (analog && std::string_view(name) != "Times") continue;
                if (auto const *rectangle = m_layout.Find(name))
                    panel({rectangle->x * display.x, rectangle->y * display.y},
                          {(rectangle->x + rectangle->width) * display.x, (rectangle->y + rectangle->height) * display.y});
            }
        }
        if (!analog) {
            auto const *speed = m_layout.Find(highStakes ? "Speedometer" : "RacerDigitalSpeedometer");
            auto const *rpm = m_layout.Find(highStakes ? "Tachometer" : "RacerDigitalTachometer");
            float const size = highStakes ? .8f : 1.f;
            if (speed) {
                float const x = (speed->x + speed->width * .5f) * display.x, y = speed->y * display.y;
                if (highStakes) {
                    DrawLabel(draw, metric ? "KPH" : "MPH", {x, y + scale}, scale * .55f, IM_COL32(56,112,224,255));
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
                    DrawLabel(draw, "RPM X1000", {x, y + scale}, scale * .5f, IM_COL32(56,112,224,255));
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
                // 夜间赛道自动切换原版 hud98.qfs 荧光绿夜光转速表（xxxH 右半图 u=0.5..1.0）
                bool const useNightDial = highStakes && night;
                draw.AddImage(m_tachometer, start, end, {useNightDial ? 0.5f : 0.f, 0.f}, {useNightDial ? 1.f : 0.5f, 1.f});
            } else if (highStakes && night && m_niteSpeedo) {
                // 夜间赛道自动切换原版 hud98.qfs 荧光绿夜光速度表 (NITE 64x128: 上半 MPH / 下半 KPH)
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
                                       {needle[2].x, needle[2].y - 1}, IM_COL32(32,32,32,255));
                draw.AddTriangleFilled({needle[0].x, needle[0].y}, {needle[1].x, needle[1].y},
                                       {needle[2].x, needle[2].y}, IM_COL32(255,0,0,255));
            }
            std::string const label = tachometer ? (telemetry.hasPowertrain ?
                (telemetry.gear < 0 ? "R" : telemetry.gear == 0 ? "N" : std::to_string(telemetry.gear)) : "--") :
                std::to_string(std::lround(telemetry.speedMetresPerSecond * (metric ? 3.6f : 2.2369f)));
            DrawLabel(draw, label, {centre.x, end.y + 2 * scale}, scale, IM_COL32(240,240,240,255));
        }
        if (standing && highStakes) {
            auto const *times = m_layout.Find("Times");
            if (times) {
                float const x = (times->x + times->width * .5f) * display.x;
                float const y = times->y * display.y;
                DrawLabel(draw, standing->finished ? "FINISH" : "TIME", {x, y + scale}, scale * .55f, IM_COL32(56,112,224,255));
                label(clock(standing->finished ? standing->elapsedTicks : standing->currentLapTicks), {x, y + 24 * scale}, .6f);
                label(standing->bestLapTicks ? clock(*standing->bestLapTicks) : "--:--.--", {x, y + 53 * scale}, .6f);
            }
            // 严格对齐原版 hud0.pos 与 feart/hud.qfs (laps / posi) 的双格原版金属青边底栏
            auto drawDualBadge = [&](ImVec2 p0, ImVec2 p1, std::string const &tag, std::string const &val) {
                float const midX = p0.x + (p1.x - p0.x) * 0.48f;
                draw.AddRectFilled(p0, {midX, p1.y}, IM_COL32(8, 22, 54, 215), 2.f * scale);
                draw.AddRectFilled({midX, p0.y}, p1, IM_COL32(2, 4, 14, 232), 2.f * scale);
                draw.AddLine({midX, p0.y}, {midX, p1.y}, IM_COL32(0, 190, 192, 220), scale);
                draw.AddRect(p0, p1, IM_COL32(0, 190, 192, 255), 2.f * scale, 0, scale);
                float const ty = p0.y + 3.f * scale;
                DrawLabel(draw, tag, {(p0.x + midX) * 0.5f, ty}, scale * 0.56f, IM_COL32(84, 152, 255, 255));
                label(val, {(midX + p1.x) * 0.5f, ty}, 0.62f);
            };
            if (auto const *laps = m_layout.Find("Laps")) {
                ImVec2 const p0{laps->x * display.x, laps->y * display.y};
                ImVec2 const p1{(laps->x + laps->width) * display.x, std::min(display.y - scale, (laps->y + laps->height) * display.y)};
                drawDualBadge(p0, p1, Loc::Tr("LAP", "圈数"), std::format("{}/{}", standing->lap, standing->lapCount));
            }
            if (auto const *position = m_layout.Find("Position"); position && standing->position > 0) {
                float const x0 = std::max(2.f * scale, position->x * display.x);
                float const w = std::max(position->width * display.x, 96.f * scale);
                ImVec2 const p0{x0, position->y * display.y};
                ImVec2 const p1{x0 + w, std::min(display.y - scale, (position->y + position->height) * display.y)};
                drawDualBadge(p0, p1, Loc::Tr("POS", "名次"), std::format("{}/{}", standing->position, standing->fieldSize));
            }
        }
        if (rearView) {
            if (auto rectangle = RearViewRectangle(version, telemetry.redlineRpm)) {
                ImVec2 const start{rectangle->x * display.x, rectangle->y * display.y};
                ImVec2 const end{(rectangle->x + rectangle->width) * display.x, (rectangle->y + rectangle->height) * display.y};
                // GL's vertical origin and a physical mirror both reverse an axis.
                draw.AddImage(rearView, start, end, {1, 1}, {0, 0});
                draw.AddRect({start.x - scale, start.y - scale}, {end.x + scale, end.y + scale}, IM_COL32(0, 190, 192, 240), 0, 0, 1.5f * scale);
                draw.AddRect(start, end, IM_COL32(180, 192, 210, 235), 0, 0, scale);
            }
        }
        return true;
    }
    void RaceHudRenderer::DrawMenuText(ImDrawList &draw, std::string const &text, ImVec2 centre, float scale, ImU32 colour) {
        if (Prepare(NFSVersion::NFS_3, 8000)) {
            DrawLabel(draw, text, {centre.x + scale, centre.y + scale}, scale, IM_COL32(0, 0, 0, 255));
            DrawLabel(draw, text, centre, scale, colour);
        } else {
            auto const size = ImGui::CalcTextSize(text.c_str());
            draw.AddText({centre.x - size.x * .5f, centre.y}, colour, text.c_str());
        }
    }

    void RaceHudRenderer::DrawField(std::span<RaceFieldEntry const> field) {
        if (!m_loaded || field.empty()) return;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);
        // 对齐原版 hud0.pos + feart/hud.qfs (oppl) 紧贴左下 POS 栏正上方，统一青色金属细框
        constexpr float PanelWidth = 186.f, RowHeight = 14.5f, Padding = 5.f;
        float const x = 2.f * scale;
        float const bottom = (m_layout.Find("Position") ? m_layout.Find("Position")->y * display.y : display.y - 24.f * scale) - 2.f * scale;
        float const y = bottom - (float(field.size()) * RowHeight + Padding * 2) * scale;
        draw.AddRectFilled({x, y}, {x + PanelWidth * scale, bottom}, IM_COL32(8, 12, 26, 175), 2.f * scale);
        draw.AddRect({x, y}, {x + PanelWidth * scale, bottom}, IM_COL32(0, 190, 192, 240), 2.f * scale, 0, scale);
        float const fontScale = std::min(scale * 0.56f, (RowHeight * 0.68f * scale) / std::max(m_font.baseline, 1.f));
        float rowY = y + (Padding + RowHeight * 0.16f) * scale;
        for (auto const &racer : field) {
            // 适度提亮暗色车漆对应的文字颜色，确保深蓝底板上清晰可读
            float const r = std::max(racer.colour[0], 0.35f);
            float const g = std::max(racer.colour[1], 0.38f);
            float const b = std::max(racer.colour[2], 0.45f);
            auto const colour = racer.player ? IM_COL32(255, 235, 110, 255)
                                             : ImGui::ColorConvertFloat4ToU32({r, g, b, 1.f});
            auto label = [&](std::string const &text, float edge, bool right, ImU32 ink) {
                std::string const loc = Loc::TranslateUI(text);
                float width{};
                if (Loc::ContainsNonAscii(loc)) {
                    ImFont *font = ImGui::GetFont();
                    float const fontSize = std::clamp(18.5f * fontScale, 11.f, 38.f);
                    width = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, loc.c_str()).x;
                } else {
                    for (unsigned char code : loc)
                        for (auto const &glyph : m_font.glyphs)
                            if (glyph.code == code) { width += glyph.advance * fontScale; break; }
                }
                float const centre = x + edge * scale + (right ? -width : width) * .5f;
                for (auto const offset : {ImVec2{-scale, 0}, ImVec2{scale, 0}, ImVec2{0, -scale}, ImVec2{0, scale}})
                    DrawLabel(draw, loc, {centre + offset.x, rowY + offset.y}, fontScale, IM_COL32(0, 0, 0, 255));
                DrawLabel(draw, loc, {centre, rowY}, fontScale, ink);
            };
            draw.PushClipRect({x + Padding * scale, y}, {x + 108 * scale, bottom}, true);
            label(racer.name.substr(0, 11), Padding, false, colour);
            draw.PopClipRect();
            std::string gap = "--------";
            if (!racer.player && racer.gapSeconds) {
                auto const hundredths = static_cast<unsigned>(std::lround(std::min(std::abs(*racer.gapSeconds), 5999.99) * 100.));
                gap = std::format("{} {}:{:02}.{:02}", *racer.gapSeconds < 0 ? "-" : "+",
                                  hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
            }
            auto const gapColour = racer.player ? IM_COL32(235, 235, 235, 255) :
                racer.gapSeconds && *racer.gapSeconds < 0 ? IM_COL32(224, 30, 22, 255) : IM_COL32(80, 235, 70, 255);
            label(gap, PanelWidth - Padding, true, gapColour);
            rowY += RowHeight * scale;
        }
    }

    void RaceHudRenderer::DrawDamageGauge(float const overallDamage, std::array<float, 6> const &zones) {
        if (!m_loaded) return;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);

        // 1:1 对齐 1999 原版 hud0.pos -> DamageMeter (右上角 0.80625..0.996875, 0.000..0.158333)
        // 并直接复用 hud98.qfs -> 4444 图集内的 4 大原版车损剪影图标（引擎/转向/车身/悬挂）！
        ImVec2 p0, p1;
        if (auto const *rect = m_layout.Find("DamageMeter")) {
            p0 = {rect->x * display.x, rect->y * display.y};
            p1 = {(rect->x + rect->width) * display.x, (rect->y + rect->height) * display.y};
        } else {
            p0 = {display.x * 0.80625f, 0.f};
            p1 = {display.x * 0.996875f, display.y * 0.158333f};
        }
        float const w = p1.x - p0.x;
        float const h = p1.y - p0.y;
        float const hdrH = 13.f * scale;

        // 与 Times / Speedometer / Tachometer 完全一致的原版科技蓝玻璃面板
        draw.AddRectFilled(p0, p1, IM_COL32(8, 12, 22, 95), 3.f * scale);
        draw.AddRectFilled(p0, {p1.x, p0.y + hdrH}, IM_COL32(2, 0, 18, 238), 3.f * scale);
        draw.AddRect(p0, p1, IM_COL32(0, 190, 192, 255), 3.f * scale, 0, scale);

        int const upgLvl = Config::get().race.playerUpgradeLevel;
        std::string const title = upgLvl > 0
            ? (Loc::IsZH() ? std::format("车损 %  LV.{}", upgLvl) : std::format("DAMAGE % LV.{}", upgLvl))
            : Loc::Tr("DAMAGE %", "车损 %");
        DrawLabel(draw, title, {(p0.x + p1.x) * 0.5f, p0.y + 1.f * scale}, scale * 0.52f, IM_COL32(56, 112, 224, 255));

        // 从 6 区真实车损映射为原版 4 大系统损伤（Engine / Steering / Body / Suspension）
        float const frontD = std::max(zones[0], zones[1]);
        float const midD = std::max(zones[2], zones[3]);
        float const rearD = std::max(zones[4], zones[5]);
        std::array<float, 4> const partDmg{
            std::clamp(frontD * 0.95f + overallDamage * 0.15f, 0.f, 1.f),
            std::clamp(frontD * 0.65f + midD * 0.45f, 0.f, 1.f),
            std::clamp(overallDamage, 0.f, 1.f),
            std::clamp(midD * 0.55f + rearD * 0.55f, 0.f, 1.f)
        };
        auto partColor = [](float v) -> ImU32 {
            v = std::clamp(v, 0.f, 1.f);
            if (v < 0.20f) return IM_COL32(80, 235, 130, 250);
            if (v < 0.50f) return IM_COL32(250, 220, 52, 255);
            if (v < 0.78f) return IM_COL32(252, 130, 32, 255);
            return IM_COL32(245, 42, 42, 255);
        };

        // 4444 图集内 4 个原版车损图标的 1px 零串边精确 UV (引擎/转向/车身/悬挂)
        struct IconUv { float u0, v0, u1, v1, aspect; };
        constexpr IconUv kPartUvs[4] = {
            { 98.f / 256.f, 229.f / 256.f, 110.f / 256.f, 249.f / 256.f, 12.f / 20.f}, // Engine
            {112.f / 256.f, 229.f / 256.f, 123.f / 256.f, 249.f / 256.f, 11.f / 20.f}, // Steering
            {124.f / 256.f, 229.f / 256.f, 136.f / 256.f, 249.f / 256.f, 12.f / 20.f}, // Body
            {138.f / 256.f, 229.f / 256.f, 146.f / 256.f, 249.f / 256.f,  8.f / 20.f}, // Suspension
        };
        float const bodyTop = p0.y + hdrH + 4.f * scale;
        float const iconH = std::max(18.f * scale, (h - hdrH) * 0.44f);
        float const slotW = w / 4.f;
        for (int i = 0; i < 4; ++i) {
            float const cx = p0.x + slotW * (static_cast<float>(i) + 0.5f);
            float const iconW = iconH * kPartUvs[i].aspect * 1.15f;
            ImU32 const tint = partColor(partDmg[i]);
            if (m_atlas) {
                ImVec2 const i0{cx - iconW * 0.5f, bodyTop};
                ImVec2 const i1{cx + iconW * 0.5f, bodyTop + iconH};
                draw.AddImage(m_atlas, {i0.x + scale, i0.y + scale}, {i1.x + scale, i1.y + scale},
                              {kPartUvs[i].u0, kPartUvs[i].v0}, {kPartUvs[i].u1, kPartUvs[i].v1}, IM_COL32(0, 0, 0, 175));
                draw.AddImage(m_atlas, i0, i1, {kPartUvs[i].u0, kPartUvs[i].v0}, {kPartUvs[i].u1, kPartUvs[i].v1}, tint);
            }
            int const pct = static_cast<int>(std::lround(partDmg[i] * 100.f));
            DrawLabel(draw, std::to_string(pct), {cx, bodyTop + iconH + 3.f * scale}, scale * 0.46f, tint);
        }

        // 若处于 1v1 孤注一掷赌车赛且未启用警车横幅，使用原版 4444 金属蓝条在后视镜下方醒目提示赌注状态
        if (Config::get().race.isHighStakes && !Config::get().race.hotPursuit) {
            float const bw = 276.f * scale;
            float const bh = 22.f * scale;
            float const bx0 = (display.x - bw) * 0.5f;
            float const by0 = 104.f * scale;
            if (m_atlas) {
                draw.AddImage(m_atlas, {bx0, by0}, {bx0 + bw, by0 + bh},
                              {0.f, 129.f / 256.f}, {113.f / 256.f, 144.f / 256.f}, IM_COL32(255, 175, 110, 235));
            } else {
                draw.AddRectFilled({bx0, by0}, {bx0 + bw, by0 + bh}, IM_COL32(62, 16, 10, 195), 3.f * scale);
            }
            draw.AddRect({bx0, by0}, {bx0 + bw, by0 + bh}, IM_COL32(250, 200, 55, 245), 3.f * scale, 0, 1.4f * scale);
            DrawLabel(draw, "HIGH STAKES 1v1  -  PINK SLIP WAGER",
                      {display.x * 0.5f, by0 + 4.f * scale}, scale * 0.44f, IM_COL32(255, 232, 120, 255));
        }
    }

    void RaceHudRenderer::DrawPursuitHud(PursuitHudState const &pursuit, BaseCamera const &camera, float const totalTime) {
        if (!m_loaded || !pursuit.active) return;
        auto &draw = *ImGui::GetBackgroundDrawList();
        auto const display = ImGui::GetIO().DisplaySize;
        float const scale = std::min(display.x / 640.f, display.y / 480.f);

        glm::mat4 const vp = camera.projectionMatrix * camera.viewMatrix;
        auto project = [&](glm::vec3 const &wp, ImVec2 &out) -> bool {
            glm::vec4 const clip = vp * glm::vec4(wp, 1.0f);
            if (clip.w <= 0.1f) return false;
            glm::vec3 const ndc = glm::vec3(clip) / clip.w;
            if (ndc.z < -1.f || ndc.z > 1.f) return false;
            out.x = (ndc.x * 0.5f + 0.5f) * display.x;
            out.y = (0.5f - ndc.y * 0.5f) * display.y;
            return true;
        };

        // 0. 空中 3D 警用直升机探照灯光锥与地面高亮追光光斑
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

        // 1. 若前方有路障/钉刺带，在路面范围内绘制贴地金属钉刺条与安全缺口标记（配合真 3D 警车阵）
        if (pursuit.hazardKind != PursuitHazardKind::None && pursuit.hazardDist > 6.f && pursuit.hazardDist < 160.f) {
            ImVec2 pL, pR, pGap;
            if (project(pursuit.hazardLeftWorld + glm::vec3(0, 0.14f, 0), pL) &&
                project(pursuit.hazardRightWorld + glm::vec3(0, 0.14f, 0), pR) &&
                project(pursuit.hazardGapCenterWorld + glm::vec3(0, 0.9f, 0), pGap)) {
                bool const flash = std::fmod(totalTime, 0.30f) < 0.15f;
                if (pursuit.hazardKind == PursuitHazardKind::SpikeStrip) {
                    // 仅在被钉刺覆盖的路面段绘制精致黑黄金属锯齿带，不再横贯出路外
                    ImVec2 const mid{(pL.x + pR.x) * 0.5f, (pL.y + pR.y) * 0.5f};
                    ImVec2 const s0 = pursuit.hazardGapLeft ? mid : pL;
                    ImVec2 const s1 = pursuit.hazardGapLeft ? pR : mid;
                    draw.AddLine(s0, s1, IM_COL32(24, 24, 28, 235), 3.6f * scale);
                    ImU32 const spikeCol = flash ? IM_COL32(255, 224, 52, 245) : IM_COL32(250, 72, 42, 245);
                    for (int k = 0; k <= 8; ++k) {
                        float const t = static_cast<float>(k) / 8.f;
                        ImVec2 const pt{s0.x + (s1.x - s0.x) * t, s0.y + (s1.y - s0.y) * t};
                        draw.AddCircleFilled(pt, 2.0f * scale, spikeCol);
                    }
                }
                if (!pursuit.beTheCop) {
                    draw.AddCircleFilled(pGap, 4.8f * scale, IM_COL32(45, 240, 95, 225));
                    DrawLabel(draw, "GAP", {pGap.x, pGap.y - 14.f * scale}, scale * 0.42f, IM_COL32(60, 255, 110, 255));
                }
            }
        }

        // 2. 右上角原版 RacerTickets / CopTickets 栏 + SpikeBelt 原版钉刺带图标（严格对齐 hud0.pos）
        bool const redPhase = std::fmod(totalTime, 0.28f) < 0.14f;
        bool const sirenGlow = pursuit.beTheCop ? pursuit.playerSirenOn : pursuit.inPursuit;
        ImU32 const borderCol = sirenGlow
            ? (redPhase ? IM_COL32(255, 45, 55, 245) : IM_COL32(45, 135, 255, 245))
            : IM_COL32(0, 190, 192, 235);

        if (auto const *tRect = m_layout.Find(pursuit.beTheCop ? "CopTickets" : "RacerTickets")) {
            ImVec2 const tp0{tRect->x * display.x, tRect->y * display.y};
            ImVec2 const tp1{(tRect->x + tRect->width) * display.x, (tRect->y + tRect->height) * display.y};
            float const th = tp1.y - tp0.y;
            draw.AddRectFilled(tp0, tp1, IM_COL32(4, 10, 26, 215), 2.f * scale);
            draw.AddRect(tp0, tp1, borderCol, 2.f * scale, 0, scale);
            if (m_copBadge) {
                float const bsz = th - 3.f * scale;
                draw.AddImage(m_copBadge, {tp0.x + 3.f * scale, tp0.y + 1.5f * scale},
                              {tp0.x + 3.f * scale + bsz, tp0.y + 1.5f * scale + bsz});
            }
            std::string const tText = pursuit.beTheCop
                ? std::format("{} {}/{}", Loc::Tr("BUSTS", "逮捕"), pursuit.arrestsCount, pursuit.totalSpeeders)
                : std::format("{} {}/{}", Loc::Tr("TICKETS", "罚单"), pursuit.ticketsIssued, pursuit.maxTickets);
            DrawLabel(draw, tText, {(tp0.x + tp1.x) * 0.5f + 7.f * scale, tp0.y + 4.f * scale}, scale * 0.46f,
                      IM_COL32(235, 245, 255, 255));
        }
        if (auto const *sRect = m_layout.Find("SpikeBelt"); sRect && m_atlas) {
            ImVec2 const sp0{sRect->x * display.x, sRect->y * display.y};
            ImVec2 const sp1{(sRect->x + sRect->width) * display.x, (sRect->y + sRect->height) * display.y};
            draw.AddRectFilled(sp0, sp1, IM_COL32(4, 10, 26, 200), 2.f * scale);
            draw.AddRect(sp0, sp1, IM_COL32(0, 190, 192, 220), 2.f * scale, 0, scale);
            bool const ready = pursuit.beTheCop ? (pursuit.roadblockCooldown <= 0.1f)
                                                : (pursuit.hazardKind != PursuitHazardKind::None);
            ImU32 const spikeTint = ready ? IM_COL32(255, 232, 120, 255) : IM_COL32(130, 145, 165, 170);
            draw.AddImage(m_atlas, {sp0.x + 4.f * scale, sp0.y + 3.f * scale}, {sp1.x - 4.f * scale, sp1.y - 3.f * scale},
                          {0.f, 240.f / 256.f}, {60.f / 256.f, 1.f}, spikeTint);
        }

        // 3. 后视镜正下方原版警用雷达条（复用 4444 原版金属蓝槽 + 原版喇叭红灯雷达条 + Cop5 银星警徽）
        float const barW = pursuit.beTheCop ? 320.f * scale : 264.f * scale;
        float const barH = 22.f * scale;
        float const bx0 = (display.x - barW) * 0.5f;
        float const by0 = 104.f * scale;
        float const bx1 = bx0 + barW;
        float const by1 = by0 + barH;

        if (m_atlas) {
            draw.AddImage(m_atlas, {bx0, by0}, {bx1, by1},
                          {0.f, 129.f / 256.f}, {113.f / 256.f, 144.f / 256.f}, IM_COL32(215, 230, 255, 230));
        } else {
            draw.AddRectFilled({bx0, by0}, {bx1, by1}, IM_COL32(8, 12, 28, 192), 3.f * scale);
        }
        draw.AddRect({bx0, by0}, {bx1, by1}, borderCol, 3.f * scale, 0, 1.5f * scale);

        // 左侧嵌入原版 4444 警用雷达喇叭+红灯条，右侧嵌入原版 Cop5 银星警徽
        float const radW = 54.f * scale;
        if (m_atlas) {
            ImU32 const radTint = (sirenGlow && redPhase) ? IM_COL32(255, 180, 180, 255) : IM_COL32(220, 238, 255, 235);
            draw.AddImage(m_atlas, {bx0 + 3.f * scale, by0 + 2.5f * scale},
                          {bx0 + 3.f * scale + radW, by1 - 2.5f * scale},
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
            radarText = std::format("TGT {}m {}KPH  {:d}:{:02d}{}",
                                    distM, static_cast<int>(std::lround(pursuit.targetSpeederKph)),
                                    sec / 60, sec % 60,
                                    pursuit.chopperActive ? "  AIR" : "");
        } else {
            int const distM = static_cast<int>(std::lround(std::min(pursuit.nearestCopDist, 999.f)));
            radarText = std::format("HEAT {}  COP {}m  ${}{}",
                                    pursuit.heatLevel, distM, pursuit.totalFines,
                                    pursuit.chopperActive ? "  AIR" : "");
        }
        float const txtCx = bx0 + radW + (barW - radW - barH) * 0.5f;
        DrawLabel(draw, radarText, {txtCx + scale, by0 + 4.5f * scale + scale}, scale * 0.44f, IM_COL32(0, 0, 0, 230));
        DrawLabel(draw, radarText, {txtCx, by0 + 4.5f * scale}, scale * 0.44f, IM_COL32(242, 246, 255, 255));

        if (pursuit.beTheCop) {
            std::string const opsHint = std::format("[UP] SIREN:{}   [L/L3] BLOCK:{}   [R/R3] CHOPPER:{}",
                                                    pursuit.playerSirenOn ? "ON" : "OFF",
                                                    pursuit.roadblockCooldown <= 0.1f ? "RDY" : std::format("{}s", int(std::ceil(pursuit.roadblockCooldown))),
                                                    pursuit.chopperCooldown <= 0.1f ? "RDY" : std::format("{}s", int(std::ceil(pursuit.chopperCooldown))));
            DrawLabel(draw, opsHint, {display.x * 0.5f, display.y - 18.f * scale}, scale * 0.38f, IM_COL32(180, 220, 255, 230));
        }

        // 4. 逮捕/被捕进度条（复用原版 4444 金属蓝槽 + 高亮条）
        if (pursuit.arrestProgress > 0.01f && !pursuit.busted) {
            float const aw = 228.f * scale;
            float const ah = 24.f * scale;
            float const ax0 = (display.x - aw) * 0.5f;
            float const ay0 = display.y * 0.70f;
            if (m_atlas) {
                draw.AddImage(m_atlas, {ax0, ay0}, {ax0 + aw, ay0 + ah},
                              {0.f, 129.f / 256.f}, {113.f / 256.f, 144.f / 256.f}, IM_COL32(180, 195, 220, 235));
                draw.AddImage(m_atlas, {ax0 + 2 * scale, ay0 + 2 * scale},
                              {ax0 + 2 * scale + (aw - 4 * scale) * pursuit.arrestProgress, ay0 + ah - 2 * scale},
                              {0.f, 160.f / 256.f}, {113.f / 256.f, 176.f / 256.f},
                              pursuit.beTheCop ? IM_COL32(120, 210, 255, 255) : IM_COL32(255, 95, 85, 255));
            } else {
                ImU32 const barFill = pursuit.beTheCop ? IM_COL32(38, 138, 250, 240) : IM_COL32(240, 35, 35, 240);
                draw.AddRectFilled({ax0, ay0}, {ax0 + aw, ay0 + ah}, IM_COL32(14, 18, 34, 215), 4.f * scale);
                draw.AddRectFilled({ax0 + 2 * scale, ay0 + 2 * scale},
                                   {ax0 + 2 * scale + (aw - 4 * scale) * pursuit.arrestProgress, ay0 + ah - 2 * scale},
                                   barFill, 3.f * scale);
            }
            draw.AddRect({ax0, ay0}, {ax0 + aw, ay0 + ah}, IM_COL32(255, 220, 80, 255), 4.f * scale, 0, 1.5f * scale);
            DrawLabel(draw, pursuit.beTheCop ? "ARRESTING SUSPECT - HOLD CLOSE!" : "BUSTED RISK - ACCELERATE!",
                      {display.x * 0.5f, ay0 + 4.f * scale}, scale * 0.46f, IM_COL32(255, 255, 255, 255));
        }

        // 5. 追逐事件横幅（热力升级 / 路障钉刺带 / 罚单 / BUSTED）
        if (!pursuit.bannerText.empty() && pursuit.bannerTimer > 0.f) {
            float const bw = 330.f * scale;
            float const bh = 24.f * scale;
            float const px0 = (display.x - bw) * 0.5f;
            float const py0 = by1 + 6.f * scale;
            if (m_atlas) {
                ImU32 const tint = pursuit.busted ? IM_COL32(255, 90, 90, 245)
                                 : (pursuit.bannerUrgent ? IM_COL32(255, 135, 120, 235) : IM_COL32(130, 235, 175, 230));
                draw.AddImage(m_atlas, {px0, py0}, {px0 + bw, py0 + bh},
                              {0.f, 129.f / 256.f}, {113.f / 256.f, 144.f / 256.f}, tint);
            } else {
                ImU32 const bg = pursuit.busted ? IM_COL32(150, 12, 18, 230)
                               : (pursuit.bannerUrgent ? IM_COL32(120, 20, 26, 205) : IM_COL32(18, 80, 42, 205));
                draw.AddRectFilled({px0, py0}, {px0 + bw, py0 + bh}, bg, 3.f * scale);
            }
            draw.AddRect({px0, py0}, {px0 + bw, py0 + bh}, borderCol, 3.f * scale, 0, scale);
            DrawLabel(draw, pursuit.bannerText, {display.x * 0.5f + scale, py0 + 5.f * scale + scale}, scale * 0.46f, IM_COL32(0, 0, 0, 230));
            DrawLabel(draw, pursuit.bannerText, {display.x * 0.5f, py0 + 5.f * scale}, scale * 0.46f, IM_COL32(255, 248, 225, 255));
        }
    }
}
