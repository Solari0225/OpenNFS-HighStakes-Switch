#pragma once

#include "../Camera/DrivingView.h"
#include "../Config.h"
#include "../Renderer/RaceHudRenderer.h"
#include "../Util/Localization.h"
#include "UIAssets.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace OpenNFS {
    // 1:1 复刻 1999 原版 NFS4 pause.mnu 与 mmnu.qfs 科技蓝金属风格赛中暂停菜单
    class RacePauseMenu {
      public:
        enum class Action { None, Continue, WatchReplay, Restart, Quit };
        enum class Page { Main, Graphics, Audio, Controls, Cameras, Hud, Restart, Quit };

        void Reset(Page initialPage = Page::Main) { m_page = initialPage; }
        bool Back() {
            if (m_page == Page::Main) return true;
            m_page = Page::Main;
            return false;
        }

        Action Draw(ParamData &parameters, DrivingView &view) {
            if (!m_assets) m_assets = UIAssets::Acquire();
            auto &io = ImGui::GetIO();
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
            float const scale = std::min(io.DisplaySize.x / 640.f, io.DisplaySize.y / 480.f);
            ImVec2 const origin{(io.DisplaySize.x - 640.f * scale) * 0.5f, (io.DisplaySize.y - 480.f * scale) * 0.5f};
            auto &draw = *ImGui::GetForegroundDrawList();
            auto pt = [&](float x, float y) { return ImVec2{origin.x + x * scale, origin.y + y * scale}; };

            auto getTex = [&](char const *name) -> GLuint {
                if (!m_assets) return 0;
                auto it = m_assets->images.find(name);
                return (it != m_assets->images.end()) ? it->second.textureID : 0;
            };
            GLuint const texBtn = getTex("nfs4Btn");
            GLuint const texBtnHi = getTex("nfs4BtnHi");
            GLuint const texWide = getTex("nfs4WideDrop");
            GLuint const texWideHi = getTex("nfs4WideDropHi");
            GLuint const texLampOn = getTex("nfs4LampOn");
            GLuint const texLampOff = getTex("nfs4LampOff");
            GLuint const texSlBg = getTex("nfs4SliderBg");
            GLuint const texSlBgHi = getTex("nfs4SliderBgHi");
            GLuint const texSlKnob = getTex("nfs4SliderKnob");
            GLuint const texSlKnobHi = getTex("nfs4SliderKnobHi");
            GLuint const texRule = getTex("nfs4HoriRule");
            GLuint const texPanT = getTex("nfs4PanT");
            GLuint const texPanB = getTex("nfs4PanB");
            GLuint const texHud4444 = getTex("nfs4HudAtlas");

            // 柔和原版纵深感深海蓝遮罩（上下略深、中区通透，隐约可见冻结赛场）
            auto &bgDraw = *ImGui::GetBackgroundDrawList();
            bgDraw.AddRectFilledMultiColor({0, 0}, {io.DisplaySize.x, io.DisplaySize.y * 0.5f},
                                           IM_COL32(2, 6, 20, 178), IM_COL32(2, 6, 20, 178),
                                           IM_COL32(4, 12, 32, 126), IM_COL32(4, 12, 32, 126));
            bgDraw.AddRectFilledMultiColor({0, io.DisplaySize.y * 0.5f}, io.DisplaySize,
                                           IM_COL32(4, 12, 32, 126), IM_COL32(4, 12, 32, 126),
                                           IM_COL32(2, 6, 20, 188), IM_COL32(2, 6, 20, 188));

            auto drawCenteredText = [&](std::string const &raw, ImVec2 center, float fontScale, ImU32 col) {
                std::string const txt = Loc::TranslateUI(raw);
                ImFont *font = ImGui::GetFont();
                if (!font) return;
                float const fs = std::clamp(20.f * fontScale, 12.f, 40.f);
                ImVec2 const sz = font->CalcTextSizeA(fs, FLT_MAX, 0.f, txt.c_str());
                draw.AddText(font, fs, {center.x - sz.x * 0.5f + scale, center.y - sz.y * 0.5f + scale}, IM_COL32(0, 0, 0, 225), txt.c_str());
                draw.AddText(font, fs, {center.x - sz.x * 0.5f, center.y - sz.y * 0.5f}, col, txt.c_str());
            };

            auto drawLeftText = [&](std::string const &raw, ImVec2 leftMid, float fontScale, ImU32 col) {
                std::string const txt = Loc::TranslateUI(raw);
                ImFont *font = ImGui::GetFont();
                if (!font) return;
                float const fs = std::clamp(19.f * fontScale, 12.f, 36.f);
                ImVec2 const sz = font->CalcTextSizeA(fs, FLT_MAX, 0.f, txt.c_str());
                draw.AddText(font, fs, {leftMid.x + scale, leftMid.y - sz.y * 0.5f + scale}, IM_COL32(0, 0, 0, 225), txt.c_str());
                draw.AddText(font, fs, {leftMid.x, leftMid.y - sz.y * 0.5f}, col, txt.c_str());
            };

            auto drawRightText = [&](std::string const &raw, ImVec2 rightMid, float fontScale, ImU32 col) {
                std::string const txt = Loc::TranslateUI(raw);
                ImFont *font = ImGui::GetFont();
                if (!font) return;
                float const fs = std::clamp(18.5f * fontScale, 12.f, 34.f);
                ImVec2 const sz = font->CalcTextSizeA(fs, FLT_MAX, 0.f, txt.c_str());
                draw.AddText(font, fs, {rightMid.x - sz.x + scale, rightMid.y - sz.y * 0.5f + scale}, IM_COL32(0, 0, 0, 225), txt.c_str());
                draw.AddText(font, fs, {rightMid.x - sz.x, rightMid.y - sz.y * 0.5f}, col, txt.c_str());
            };

            // 顶部居中 1999 原版 hud98.qfs 银蓝 NFS 徽标 + 页面标题（精确裁切 UV 零串边）
            if (texHud4444) {
                draw.AddImage(texHud4444, pt(268, 8), pt(372, 44),
                              {153.f / 256.f, 161.f / 256.f}, {255.f / 256.f, 195.f / 256.f});
            }
            char const *pageTitle = "Game Paused";
            switch (m_page) {
            case Page::Graphics: pageTitle = "Graphics"; break;
            case Page::Audio:    pageTitle = "Audio"; break;
            case Page::Controls: pageTitle = "Controllers"; break;
            case Page::Cameras:  pageTitle = "Cameras"; break;
            case Page::Hud:      pageTitle = "Heads Up Display"; break;
            case Page::Restart:  pageTitle = "Restart"; break;
            case Page::Quit:     pageTitle = "Quit"; break;
            default: break;
            }
            drawCenteredText(pageTitle, pt(320, 60), scale * 1.02f, IM_COL32(118, 212, 255, 255));

            // 1999 原版 mmnu.qfs 顶底金属檐饰 (PanT / PanB) 包夹柔和玻璃底板（告别生硬荧光方框！）
            {
                float const xL = (m_page == Page::Main) ? 186.f : 96.f;
                float const xR = (m_page == Page::Main) ? 454.f : 544.f;
                float const yT = 84.f;
                float const yB = 410.f;
                draw.AddRectFilledMultiColor(pt(xL, yT + 14.f), pt(xR, yB - 6.f),
                                             IM_COL32(4, 14, 38, 178), IM_COL32(4, 14, 38, 178),
                                             IM_COL32(2, 8, 24, 198), IM_COL32(2, 8, 24, 198));
                if (texPanT) {
                    draw.AddImage(texPanT, pt(xL, yT - 12.f), pt(xR, yT + 22.f));
                } else if (texRule) {
                    draw.AddImage(texRule, pt(xL, yT), pt(xR, yT + 6.f));
                }
                if (texPanB) {
                    draw.AddImage(texPanB, pt(xL, yB - 10.f), pt(xR, yB + 4.f));
                } else if (texRule) {
                    draw.AddImage(texRule, pt(xL, yB - 4.f), pt(xR, yB + 2.f));
                }
                // 细腻左右侧暗蓝纵线与 PanT/PanB 端头严丝合缝
                draw.AddLine(pt(xL + 0.5f, yT + 16.f), pt(xL + 0.5f, yB - 6.f), IM_COL32(42, 138, 216, 155), 1.2f * scale);
                draw.AddLine(pt(xR - 0.5f, yT + 16.f), pt(xR - 0.5f, yB - 6.f), IM_COL32(42, 138, 216, 155), 1.2f * scale);
            }

            ImGui::SetNextWindowPos({0, 0});
            ImGui::SetNextWindowSize(io.DisplaySize);
            ImGui::Begin("Race pause", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

            // 1. 原版流线胶囊按钮 (ndn1 / ndh1, 严格维持扁长金属比例)
            auto nfsButton = [&](char const *id, char const *label, float cx, float y, float width = 200.f) -> bool {
                constexpr float kH = 21.f;
                ImVec2 const top = pt(cx - width * 0.5f, y);
                ImVec2 const bot = pt(cx + width * 0.5f, y + kH);
                ImGui::SetCursorScreenPos(top);
                bool const clicked = ImGui::InvisibleButton(id, {width * scale, kH * scale});
                bool const active = ImGui::IsItemHovered() || ImGui::IsItemFocused();
                GLuint const tex = active && texBtnHi ? texBtnHi : texBtn;
                if (tex) {
                    draw.AddImage(tex, top, bot);
                } else {
                    draw.AddRectFilled(top, bot, active ? IM_COL32(28, 86, 170, 235) : IM_COL32(10, 32, 78, 225), 4.f * scale);
                }
                drawCenteredText(label, pt(cx, y + kH * 0.5f), scale * 0.76f,
                                 active ? IM_COL32(255, 244, 120, 255) : IM_COL32(188, 228, 255, 255));
                return clicked;
            };

            // 2. 原版宽金属开关/循环下拉条 (mb01 / mb02 + L_gl / L_of 指示灯)
            auto nfsOptionRow = [&](char const *id, char const *label, std::string const &valText, float y, bool lit) -> int {
                constexpr float kW = 406.f;
                constexpr float kH = 22.f;
                float const x0 = 320.f - kW * 0.5f;
                ImVec2 const top = pt(x0, y);
                ImVec2 const bot = pt(x0 + kW, y + kH);
                ImGui::SetCursorScreenPos(top);
                bool const clicked = ImGui::InvisibleButton(id, {kW * scale, kH * scale});
                bool const active = ImGui::IsItemHovered() || ImGui::IsItemFocused();
                int delta = 0;
                if (clicked) delta = +1;
                if (active && ImGui::IsKeyPressed(ImGuiKey_RightArrow)) delta = +1;
                if (active && ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) delta = -1;
                GLuint const bg = active && texWideHi ? texWideHi : texWide;
                if (bg) {
                    draw.AddImage(bg, top, bot);
                } else {
                    draw.AddRectFilled(top, bot, active ? IM_COL32(24, 78, 158, 235) : IM_COL32(8, 26, 68, 225), 3.f * scale);
                }
                GLuint const lamp = lit ? texLampOn : texLampOff;
                if (lamp) {
                    draw.AddImage(lamp, pt(x0 + 12.f, y + 3.f), pt(x0 + 28.f, y + 19.f));
                }
                drawLeftText(label, pt(x0 + 34.f, y + kH * 0.5f), scale * 0.74f,
                             active ? IM_COL32(255, 244, 120, 255) : IM_COL32(188, 228, 255, 255));
                drawRightText(valText, pt(x0 + kW - 28.f, y + kH * 0.5f), scale * 0.72f,
                              lit ? IM_COL32(255, 232, 108, 255) : IM_COL32(160, 198, 238, 240));
                return delta;
            };

            // 3. 原版金属滑槽 (BkNo / BkHi) + 青白发光滑块头 (SlNo / SlGl)
            auto nfsSliderRow = [&](char const *id, char const *label, std::string const &valText,
                                    float &norm, float step, float y) -> bool {
                constexpr float kW = 406.f;
                constexpr float kH = 24.f;
                float const x0 = 320.f - kW * 0.5f;
                ImVec2 const top = pt(x0, y);
                ImVec2 const bot = pt(x0 + kW, y + kH);
                ImGui::SetCursorScreenPos(top);
                ImGui::InvisibleButton(id, {kW * scale, kH * scale});
                bool const active = ImGui::IsItemHovered() || ImGui::IsItemFocused() || ImGui::IsItemActive();
                bool changed = false;
                if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    float const trackL = origin.x + (x0 + kW * 0.38f) * scale;
                    float const trackR = origin.x + (x0 + kW * 0.90f) * scale;
                    float const t = std::clamp((io.MousePos.x - trackL) / std::max(1.f, trackR - trackL), 0.f, 1.f);
                    if (std::abs(t - norm) > 0.002f) { norm = t; changed = true; }
                }
                if (active && ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
                    norm = std::clamp(norm - step, 0.f, 1.f); changed = true;
                }
                if (active && ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
                    norm = std::clamp(norm + step, 0.f, 1.f); changed = true;
                }
                GLuint const bg = active && texSlBgHi ? texSlBgHi : texSlBg;
                if (bg) {
                    draw.AddImage(bg, top, bot);
                } else {
                    draw.AddRectFilled(top, bot, IM_COL32(10, 28, 72, 225), 3.f * scale);
                }
                float const centerY = y + 8.5f;
                drawLeftText(std::string(label) + " " + valText, pt(x0 + 16.f, centerY), scale * 0.68f,
                             active ? IM_COL32(255, 244, 120, 255) : IM_COL32(190, 228, 255, 255));
                GLuint const knob = active && texSlKnobHi ? texSlKnobHi : texSlKnob;
                if (knob) {
                    float const kw = active ? 24.f : 20.f;
                    float const kh = active ? 18.f : 13.f;
                    float const kx = x0 + kW * 0.38f + (kW * 0.52f - kw) * std::clamp(norm, 0.f, 1.f);
                    draw.AddImage(knob, pt(kx, centerY - kh * 0.5f), pt(kx + kw, centerY + kh * 0.5f));
                }
                return changed;
            };

            Action action = Action::None;
            auto &config = Config::get();

            if (m_page == Page::Main) {
                // 1:1 对齐原版 pause.mnu 纵向功能菜单 + 底部横排三键
                if (nfsButton("##gfx",  "Graphics",          320, 114, 212)) m_page = Page::Graphics;
                if (nfsButton("##aud",  "Audio",             320, 148, 212)) m_page = Page::Audio;
                if (nfsButton("##ctl",  "Controllers",       320, 182, 212)) m_page = Page::Controls;
                if (nfsButton("##cam",  "Cameras",           320, 216, 212)) m_page = Page::Cameras;
                if (nfsButton("##hud",  "Heads Up Display",  320, 250, 212)) m_page = Page::Hud;
                if (nfsButton("##rep",  "Watch Replay",      320, 294, 212)) action = Action::WatchReplay;
                if (nfsButton("##lng",  config.display.chineseLanguage ? "语言: 简体中文" : "Language: English", 320, 340, 212)) {
                    config.SetChineseLanguage(!config.display.chineseLanguage);
                }

                // 底部三键对齐原版 pause.mnu (y=440: Continue / Restart / Quit)
                if (nfsButton("##cont", "Continue", 118, 438, 152)) action = Action::Continue;
                if (nfsButton("##rest", "Restart",  320, 438, 152)) m_page = Page::Restart;
                if (nfsButton("##quit", "Quit",     522, 438, 152)) m_page = Page::Quit;
            } else {
                switch (m_page) {
                case Page::Graphics: {
                    if (nfsOptionRow("##g3d", Loc::Tr("Render Mode", "渲染引擎"),
                                     config.display.glide3dfxMode ? Loc::Tr("3dfx Glide HD", "3dfx Glide 高清")
                                                                  : Loc::Tr("Modern 3D", "现代 3D 光照"),
                                     104, config.display.glide3dfxMode) != 0) {
                        config.display.glide3dfxMode = !config.display.glide3dfxMode;
                        parameters.useClassicGraphics = config.display.glide3dfxMode;
                        config.SavePreferences();
                    }
                    {
                        char const *aaLabels[3] = {
                            Loc::Tr("Off", "关闭"),
                            "FXAA",
                            Loc::Tr("SSAA Super", "SSAA 超采样")
                        };
                        int const aaCur = std::clamp(config.display.antiAliasing, 0, 2);
                        int const d = nfsOptionRow("##gaa", Loc::Tr("Anti-Aliasing", "抗锯齿"),
                                                   aaLabels[aaCur], 133, aaCur != 0);
                        if (d != 0) {
                            config.display.antiAliasing = (aaCur + d + 3) % 3;
                            config.SavePreferences();
                        }
                    }
                    {
                        char const *fogLabels[4] = {
                            Loc::Tr("Off", "关闭"),
                            Loc::Tr("3dfx Classic", "3dfx 原版浓雾"),
                            Loc::Tr("HD Widescreen", "高清远景雾"),
                            Loc::Tr("Exclude Clouds", "排除云层雾")
                        };
                        int d = nfsOptionRow("##gfog", Loc::Tr("Glide Fog", "3dfx 雾效"),
                                             fogLabels[std::clamp(config.display.glideFogStyle, 0, 3)],
                                             162, config.display.glideFogStyle != 0);
                        if (d != 0) {
                            config.display.glideFogStyle = (config.display.glideFogStyle + d + 4) % 4;
                            config.SavePreferences();
                        }
                    }
                    if (nfsOptionRow("##gdith", Loc::Tr("3dfx 16-bit Dither", "3dfx 复古色阶抖动"),
                                     config.display.glideDither ? Loc::Tr("On", "开") : Loc::Tr("Off", "关"),
                                     191, config.display.glideDither) != 0) {
                        config.display.glideDither = !config.display.glideDither;
                        config.SavePreferences();
                    }
                    {
                        float norm = std::clamp((config.display.cameraFov - 55.f) / 35.f, 0.f, 1.f);
                        std::string const fovStr = std::format("{}°", static_cast<int>(std::lround(config.display.cameraFov)));
                        if (nfsSliderRow("##gfov", Loc::Tr("FOV", "视野"), fovStr, norm, 1.f / 35.f * 3.f, 220)) {
                            config.display.cameraFov = std::clamp(55.f + norm * 35.f, 55.f, 90.f);
                            config.fov = config.display.cameraFov;
                            config.SavePreferences();
                        }
                    }
                    if (nfsOptionRow("##gdmg", Loc::Tr("Car Damage", "车辆损伤"),
                                     config.race.damageEnabled ? Loc::Tr("On", "开启") : Loc::Tr("Off", "关闭"),
                                     251, config.race.damageEnabled) != 0) {
                        config.race.damageEnabled = !config.race.damageEnabled;
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##gfps", Loc::Tr("Show FPS", "显示帧率 FPS"),
                                     config.display.showFps ? Loc::Tr("On", "开") : Loc::Tr("Off", "关"),
                                     280, config.display.showFps) != 0) {
                        config.display.showFps = !config.display.showFps;
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##gsky", Loc::Tr("Sky Dome", "动态天空"),
                                     parameters.drawSkydome ? Loc::Tr("On", "开") : Loc::Tr("Off", "关"),
                                     309, parameters.drawSkydome) != 0) {
                        parameters.drawSkydome = !parameters.drawSkydome;
                    }
                    if (nfsOptionRow("##gskid", Loc::Tr("Skid Marks", "轮胎胎印"),
                                     parameters.drawSkidMarks ? Loc::Tr("On", "开") : Loc::Tr("Off", "关"),
                                     338, parameters.drawSkidMarks) != 0) {
                        parameters.drawSkidMarks = !parameters.drawSkidMarks;
                    }
                    if (nfsOptionRow("##glang", Loc::Tr("Language", "界面语言"),
                                     config.display.chineseLanguage ? "简体中文" : "English",
                                     367, config.display.chineseLanguage) != 0) {
                        config.SetChineseLanguage(!config.display.chineseLanguage);
                    }
                    break;
                }
                case Page::Audio: {
                    float mVol = static_cast<float>(config.audio.musicVolume);
                    if (nfsSliderRow("##amv", Loc::Tr("Music", "音乐"),
                                     std::format("{}%", int(std::lround(mVol * 100.f))), mVol, 0.05f, 154)) {
                        config.audio.musicVolume = mVol;
                        config.SavePreferences();
                    }
                    float eVol = config.audio.effectsVolume;
                    if (nfsSliderRow("##aev", Loc::Tr("SFX", "音效"),
                                     std::format("{}%", int(std::lround(eVol * 100.f))), eVol, 0.05f, 200)) {
                        config.audio.effectsVolume = eVol;
                        config.SavePreferences();
                    }
                    break;
                }
                case Page::Controls: {
                    char const *linesEn[] = {
                        "ZR / A : Accelerate       ZL / B : Brake / Reverse",
                        "L-STICK : Steer           Y : Handbrake Drift",
                        "L / R : Shift Down / Up   X : Cycle Camera View",
                        "UP : Headlights / Siren   DOWN : Reset Car",
                        "MINUS : Cycle Minimap     + : Pause Menu",
                        "BE THE COP : UP Siren | L/L3 Roadblock | R/R3 Chopper",
                        "REPLAY : A Play/Pause | L/R Speed | X Cam | B/+ Exit"
                    };
                    char const *linesZh[] = {
                        "ZR / A : 油门加速        ZL / B : 刹车 / 倒车",
                        "左摇杆 : 精准转向        Y : 手刹漂移",
                        "L / R : 手动降挡 / 升挡  X : 切换驾驶视角",
                        "方向上 : 大灯 / 警笛     方向下 : 复位赛车",
                        "MINUS : 切换小地图       + 键 : 暂停菜单",
                        "扮演警察 : 上键警笛 | L/L3 叫路障 | R/R3 叫直升机",
                        "多机位回放 : A 暂停 | L/R 变速 | X 切机位 | B/+ 退出"
                    };
                    for (int i = 0; i < 7; ++i) {
                        ImU32 const col = i >= 5 ? IM_COL32(255, 228, 108, 255) : IM_COL32(205, 232, 255, 255);
                        drawLeftText(Loc::IsZH() ? linesZh[i] : linesEn[i], pt(124.f, 134.f + i * 35.f), scale * 0.68f, col);
                    }
                    break;
                }
                case Page::Cameras: {
                    char const *views[4] = {
                        Loc::Tr("Cockpit", "车内驾驶舱"),
                        Loc::Tr("Near Chase", "近尾跟随"),
                        Loc::Tr("Far Chase", "远尾跟随"),
                        Loc::Tr("Orbit", "自由环绕")
                    };
                    for (int i = 0; i < 4; ++i) {
                        if (nfsOptionRow(std::format("##cam{}", i).c_str(), views[i],
                                         int(view) == i ? Loc::Tr("Active", "当前视角") : "",
                                         142.f + i * 42.f, int(view) == i) != 0) {
                            view = DrivingView(i);
                        }
                    }
                    break;
                }
                case Page::Hud: {
                    char const *layouts[4] = {
                        Loc::Tr("Original Big Dials", "原版大双表盘"),
                        Loc::Tr("Top Classic Dials", "顶部双小表盘"),
                        Loc::Tr("NFS3 Classic", "NFS3 经典风格"),
                        Loc::Tr("Off", "关闭")
                    };
                    int curLayout = !config.display.raceHud ? 3
                        : (config.display.hudTheme == HudTheme::HotPursuit ? 2 : (config.display.hudLayout == 1 ? 0 : 1));
                    if (int d = nfsOptionRow("##hly", Loc::Tr("HUD Layout", "HUD 布局风格"), layouts[curLayout], 116, curLayout != 3); d != 0) {
                        int const next = (curLayout + d + 4) % 4;
                        if (next == 0) { config.display.raceHud = true; config.display.hudTheme = HudTheme::HighStakes; config.display.hudLayout = 1; }
                        else if (next == 1) { config.display.raceHud = true; config.display.hudTheme = HudTheme::HighStakes; config.display.hudLayout = 0; }
                        else if (next == 2) { config.display.raceHud = true; config.display.hudTheme = HudTheme::HotPursuit; }
                        else { config.display.raceHud = false; }
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##hdst", Loc::Tr("Damage Meter", "车损表样式"),
                                     config.display.damageHudStyle == 0 ? Loc::Tr("Original Bars", "原版四槽条形") : Loc::Tr("Icons %", "原版图标百分比"),
                                     152, config.display.damageHudStyle == 0) != 0) {
                        config.display.damageHudStyle = 1 - config.display.damageHudStyle;
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##han", Loc::Tr("Gauge Type", "仪表类型"),
                                     config.display.analogHud ? Loc::Tr("Analog", "原版指针") : Loc::Tr("Digital", "纯数字"),
                                     188, config.display.analogHud) != 0) {
                        config.display.analogHud = !config.display.analogHud;
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##hmr", Loc::Tr("Rear View Mirror", "车内后视镜"),
                                     config.display.rearViewMirror ? Loc::Tr("On", "开启") : Loc::Tr("Off", "关闭"),
                                     224, config.display.rearViewMirror) != 0) {
                        config.display.rearViewMirror = !config.display.rearViewMirror;
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##hmt", Loc::Tr("Speed Units", "速度单位"),
                                     config.display.metricHud ? "km/h" : "mph",
                                     260, config.display.metricHud) != 0) {
                        config.display.metricHud = !config.display.metricHud;
                        config.SavePreferences();
                    }
                    if (nfsOptionRow("##hmp", Loc::Tr("Track Map", "赛道小地图"),
                                     parameters.drawMinimap ? Loc::Tr("On", "开启") : Loc::Tr("Off", "关闭"),
                                     296, parameters.drawMinimap) != 0) {
                        parameters.drawMinimap = !parameters.drawMinimap;
                    }
                    if (nfsOptionRow("##hlm", Loc::Tr("3D Radar Map", "3D 雷达地图"),
                                     config.display.legacyMinimap ? Loc::Tr("On", "开启") : Loc::Tr("Off", "关闭"),
                                     332, config.display.legacyMinimap) != 0) {
                        config.display.legacyMinimap = !config.display.legacyMinimap;
                        config.SavePreferences();
                    }
                    break;
                }
                case Page::Restart:
                    drawCenteredText("Restart this race from the starting grid?", pt(320, 240), scale * 0.85f, IM_COL32(255, 232, 130, 255));
                    break;
                case Page::Quit:
                    drawCenteredText("Leave this race and return to the main menu?", pt(320, 240), scale * 0.85f, IM_COL32(255, 232, 130, 255));
                    break;
                default: break;
                }

                if (m_page == Page::Restart || m_page == Page::Quit) {
                    if (nfsButton("##yes", "Yes", 232, 342, 148)) action = m_page == Page::Restart ? Action::Restart : Action::Quit;
                    if (nfsButton("##no",  "No",  408, 342, 148)) m_page = Page::Main;
                } else {
                    if (nfsButton("##done", "Done", 320, 438, 168)) m_page = Page::Main;
                }
            }

            ImGui::End();
            return action;
        }

      private:
        Page m_page{Page::Main};
        RaceHudRenderer m_art;
        std::shared_ptr<UIAssets const> m_assets;
    };
} // namespace OpenNFS
