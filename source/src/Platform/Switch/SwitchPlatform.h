#pragma once

#include <cstdint>

namespace OpenNFS::SwitchPlatform {
    struct AnalogInput {
        float steerX{0.f};     // 左摇杆 X 轴 [-1.0, +1.0]，右为正
        float steerY{0.f};     // 左摇杆 Y 轴 [-1.0, +1.0]，上为正
        float rightX{0.f};     // 右摇杆 X 轴 [-1.0, +1.0]
        float rightY{0.f};     // 右摇杆 Y 轴 [-1.0, +1.0]
        float throttle{0.f};   // 0..1 (ZR / A)
        float brake{0.f};      // 0..1 (ZL / B)
        bool hasAnalogSteer{false};
        bool touchDown{false};
        double touchX{0.0};
        double touchY{0.0};
        bool debugTogglePressed{false}; // L3+R3 或 L+R+Minus 切 ImGui 调试窗
    };

    AnalogInput const &GetAnalogInput();
    void SetMenuMode(bool inMenu);
    bool IsMenuMode();
    int GetWidth();
    int GetHeight();
    bool IsDocked();
    bool IsAppletMode();
} // namespace OpenNFS::SwitchPlatform
