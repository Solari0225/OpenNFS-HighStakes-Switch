#pragma once
#include "Race/OpponentSettings.h"
#include "Physics/PhysicsModels.h"
#include "Physics/PhysicsCompatibility.h"
#include <cstdint>
#include <string>
#include <vector>

namespace OpenNFS {
    enum class HudTheme { Automatic, HotPursuit, HighStakes };
    struct AudioSettings {
        double musicVolume{.35};
        float effectsVolume{1.f};
        std::vector<std::string> excludedMenuSongs;
    };
    struct DisplaySettings {
        HudTheme hudTheme{HudTheme::Automatic};
        bool analogHud{true}, rearViewMirror{true}, raceHud{true}, metricHud{true};
        int hudLayout{1};      // 1=原版经典右下大表盘(hud1.pos), 0=原版顶部双小表盘(hud0.pos)
        int damageHudStyle{0}; // 0=原版四槽条形车损(damb), 1=原版图标百分比(dami)
        bool legacyMinimap{}, debugOverlay{};
        // 第三方与 3dfx Glide HD 增强选项 + 双语切换
        bool chineseLanguage{false};        // false=English, true=简体中文（Switch 端默认按系统语言自动分配）
        bool languageManualOverride{false}; // true=用户在游戏内手动指定了与系统不同的语言
        bool glide3dfxMode{true};    // true=3dfx Glide HD (默认), false=Modern 3D
        int antiAliasing{1};         // 0=Off, 1=FXAA (默认), 2=SSAA
        int glideFogStyle{1};        // 0=Off, 1=3dfx Classic(1.0x), 2=HD Widescreen(2.2x), 3=Exclude Clouds
        bool glideDither{false};     // 3dfx Voodoo 4x4 16-bit 复古色阶抖动
        float cameraFov{62.f};       // 55~90 度宽屏视野
        bool showFps{false};         // 右上/左上紧凑帧率显示
        int HudChoice() const { return raceHud ? int(hudTheme) : 3; }
        void SetHudChoice(int choice) {
            if (choice < 0 || choice > 3) return;
            raceHud = choice != 3;
            if (raceHud) hudTheme = HudTheme(choice);
        }
    };
    // Consumed when a race is constructed. Live rendering options belong to
    // ParamData; changing these setup values does not mutate an existing race.
    struct RaceSetup {
        std::uint32_t nRacers{};
        OpponentSettings opponents;
        bool automaticTransmission{true}, raceWeather{}, raceNight{};
        bool hotPursuit{false};
        bool beTheCop{false};
        bool trafficEnabled{true};
        bool damageEnabled{true};
        bool reverseTrack{false};
        bool mirroredTrack{false};
        // 4 项车辆调校滑块（0.0 ~ 1.0，0.5 为原厂默认）
        float tuneBrakeBalance{0.5f};  // 0=偏后轮, 1=偏前轮
        float tuneGearRatio{0.5f};     // 0=高加速密齿, 1=高极速疏齿
        float tuneDownforce{0.5f};     // 0=低阻极速, 1=高下压力抓地
        float tuneSuspension{0.5f};    // 0=偏软舒适, 1=偏硬竞技
        // 生涯、改装与孤注一掷赌车运行参数（由生涯管理器或测试配置写入）
        bool isCareerRace{false};
        bool isHighStakes{false};
        bool forceChopperDemo{false};
        bool forceRoadblockDemo{false};
        bool autoReplayDemo{false};
        int autoPauseDemo{0}; // 仅自动化测试：1=暂停主菜单，2=暂停画面子页
        int playerUpgradeLevel{0};
        float playerInitialDamage{0.f};
        std::string careerEventId{};
        std::string careerOpponentCar{};
        int careerLaps{2};
        int quickRaceLaps{2};
        bool preferOriginalPhysics{true};
        PhysicsModel physicsModel{PhysicsModel::NFS3_PC};
        void ResolvePhysics(NFSVersion car, NFSVersion track) {
            physicsModel = PhysicsModel::BULLET;
            if (!preferOriginalPhysics) return;
            for (auto model : {PhysicsModel::NFS3_PC, PhysicsModel::NFS4_PC})
                if (CheckPhysicsCompatibility(model, car, track).supported) physicsModel = model;
        }
    };
    struct UserSettings {
        AudioSettings audio;
        DisplaySettings display;
        RaceSetup race;
        bool classicMenu{};
        std::string debugWindowLayout;
    };
}
