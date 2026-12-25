#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace OpenNFS::HudGauges {
    // Small analog HUD gauges, recovered from 0x004d36d0 and 0x004d4980.
    // Coordinates are framebuffer pixels, with Y increasing downwards.
    struct GaugePoint { float x{}, y{}; };
    using GaugeNeedle = std::array<GaugePoint, 3>;

    enum class GaugeKind { Speedometer, Tachometer };

    inline GaugeNeedle HighStakesNeedle(GaugeKind kind, float reading,
                                       float left, float top, float right, float bottom) {
        constexpr float atlasFaceSize = 64.f;
        constexpr float radiansPerTurn = 6.2831854820251465f;
        constexpr float speedTurnsPerMetrePerSecond = .007456333376467228f;
        constexpr float tachometerTurnsPerRpm = .00008547008474124596f;
        constexpr float needleLength = 21.33333396911621f;
        constexpr float needleLengthMultiplier = 1.25f;
        constexpr float needleBaseWidth = 4.f;

        float const scale = (right - left) / atlasFaceSize;
        GaugePoint const centre{(right - left) * .5f + left, (bottom - top) * .5f + top};
        float const turns = kind == GaugeKind::Speedometer ?
            reading * speedTurnsPerMetrePerSecond + .25f : reading * tachometerTurnsPerRpm + .32f;
        float const angle = turns * radiansPerTurn;
        float const cosine = std::cos(angle), sine = std::sin(angle);
        // Perpendicular to the needle. The original uses a slope and square root;
        // this equivalent unit vector also remains finite on the horizontal axis.
        float const halfWidth = scale * needleBaseWidth * .5f;
        float const sideX = halfWidth * std::abs(sine);
        float const sideY = -halfWidth * std::copysign(1.f, sine) * cosine;
        float const tipLength = scale * needleLengthMultiplier * needleLength;
        float const tailX = cosine * needleLength * .5f, tailY = sine * needleLength * .5f;
        return {{{centre.x + tipLength * cosine, centre.y + tipLength * sine},
                 {(centre.x + sideX) - tailX, (centre.y + sideY) - tailY},
                 {(centre.x - sideX) - tailX, (centre.y - sideY) - tailY}}};
    }

    // NFS3 0x0048a220 / 0x00489e00. Its needles end at the hub, without the
    // High Stakes tail, and its tachometer uses a different angular scale.
    inline GaugeNeedle HotPursuitNeedle(GaugeKind kind, float reading,
                                       float left, float top, float right, float bottom) {
        constexpr float speedTurnsPerMetrePerSecond = .007456333376467228f;
        constexpr float tachometerTurnsPerRpm = .00010101010411744937f;
        constexpr double radiansPerTurn = 6.283184714; // Original double constant.
        float const scale = (right - left) / 64.f;
        GaugePoint const centre{(left + right) * .5f, (top + bottom) * .5f};
        float const turns = kind == GaugeKind::Speedometer ?
            reading * speedTurnsPerMetrePerSecond + .25f : reading * tachometerTurnsPerRpm + .3f;
        float const angle = static_cast<float>(turns * radiansPerTurn);
        float const cosine = std::cos(angle), sine = std::sin(angle);
        float const length = scale * 21.33333396911621f;
        float const halfWidth = scale * 2.f;
        float const sideX = halfWidth * std::abs(sine);
        float const sideY = -halfWidth * std::copysign(1.f, sine) * cosine;
        return {{{centre.x + length * cosine, centre.y + length * sine},
                 {centre.x + sideX, centre.y + sideY}, {centre.x - sideX, centre.y - sideY}}};
    }

    // 1999 原版 NFS4 大号双圆表盘指针 (hud1.pos: 4444 BigSpeedometer 98.5x88.5 + xxxB BigTachometer 80x72)
    // 经原版贴图网格逐像素测绘：大速度表圆心 (0.5025, 0.5480)，0..250 mph 精确对应 130°..380° (1 mph = 1.0°)；
    // 大转速表圆心 (0.5000, 0.5556)，0..9 x1000 RPM 精确对应 130.6°..396.3° (每 1000 RPM = 29.52°)。
    inline GaugeNeedle HighStakesBigNeedle(GaugeKind kind, float reading,
                                           float left, float top, float right, float bottom,
                                           float widthScale = 1.f) {
        constexpr float kDegToRad = 3.14159265358979323846f / 180.f;
        float const w = right - left;
        float const h = bottom - top;
        GaugePoint centre{};
        float deg = 130.f;
        float tipLen = 0.f, tailLen = 0.f, halfW = 0.f;
        if (kind == GaugeKind::Speedometer) {
            centre = {left + w * 0.5025f, top + h * 0.5480f};
            float const mph = std::clamp(reading * 2.2369363f, 0.f, 255.f);
            deg = 130.0f + mph * 1.0f;
            tipLen = w * (39.0f / 98.5f);
            tailLen = w * (3.0f / 98.5f);
            halfW = w * (2.25f / 98.5f) * widthScale;
        } else {
            centre = {left + w * 0.5000f, top + h * 0.5556f};
            float const kRpm = std::clamp(reading / 1000.f, 0.f, 9.35f);
            deg = 130.6f + kRpm * 29.52f;
            tipLen = w * (30.5f / 80.0f);
            tailLen = w * (2.6f / 80.0f);
            halfW = w * (2.15f / 80.0f) * widthScale;
        }
        float const rad = deg * kDegToRad;
        float const c = std::cos(rad), s = std::sin(rad);
        float const px = -s * halfW, py = c * halfW;
        return {{{centre.x + tipLen * c, centre.y + tipLen * s},
                 {centre.x - tailLen * c + px, centre.y - tailLen * s + py},
                 {centre.x - tailLen * c - px, centre.y - tailLen * s - py}}};
    }

    // NFS4 0x004ceb30 / NFS3 0x0047f340 choose the texture's red band.
    // Return the numeric prefix of the 400H/L/B ... 900H/L/B texture name.
    inline int TachometerFace(int redlineRpm) {
        int const markedRedline = static_cast<int>((int64_t(std::clamp(redlineRpm, 0, 20000)) * 5) / 6);
        int const step = std::clamp((markedRedline - 3751) / 500, 0, 10);
        return 400 + step * 50;
    }
}
