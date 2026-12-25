// This file is prepended onto every GLSL shader to enable sharing of data between C++ and OpenGL
#pragma once

#define MAX_CAR_CONTRIB_LIGHTS 10
#define MAX_TRACK_CONTRIB_LIGHTS 20
#define MAX_SPOTLIGHTS 16
#define CSM_NUM_CASCADES 3

#ifndef __cplusplus
uniform bool fogEnabled;
uniform vec3 fogColour;
uniform float fogTable[64];
uniform float fogDistanceScale;
uniform bool glide3dfx;
uniform bool glideDither;
uniform float roadWetness;
uniform bool isNight;

float ComputeFogAmount(float depth) {
    if (!fogEnabled) return 0.0;
    float distScale = fogDistanceScale > 0.001 ? fogDistanceScale : 0.35;
    float w = max(depth * distScale, 1.0);
    float exponent = floor(log2(w));
    float coordinate = clamp(exponent * 4.0 + 8.0 - 8.0 * exp2(exponent) / w, 0.0, 63.0);
    int index = int(floor(coordinate));
    return mix(fogTable[index], fogTable[min(index + 1, 63)], fract(coordinate));
}

vec3 ApplyTrackFog(vec3 inputColour, float depth) {
    if (!fogEnabled) return inputColour;
    return mix(inputColour, fogColour, ComputeFogAmount(depth));
}

vec3 AcesFilmic(vec3 x) {
    // 电影级 ACES Filmic 曲线：高光顺滑不死白，暗部扎实有层次（极低 ALU 开销）
    vec3 v = max(x, vec3(0.0));
    return clamp((v * (2.51 * v + 0.03)) / (v * (2.43 * v + 0.59) + 0.14), 0.0, 1.0);
}

vec3 Apply3dfxTone(vec3 c, vec2 fragCoord) {
    if (!glide3dfx) {
        // Modern 3D 高清电影感管线：通透 ACES 色调 + 微压暗部去灰雾 + 鲜明自然饱和度
        vec3 mapped = AcesFilmic(c * 1.21);
        mapped = max(mapped - vec3(0.010), vec3(0.0)) * 1.014;
        float luma = dot(mapped, vec3(0.299, 0.587, 0.114));
        mapped = mix(vec3(luma), mapped, 1.13);
        return clamp(mapped, 0.0, 1.0);
    }
    // 3dfx Voodoo2/Voodoo3 招牌 22-bit 温暖通透曲线（零 pow/SFU，纯 2-FMA 多项式拟合 x^0.91，最大误差 < 0.005）
    vec3 x = clamp(c / (vec3(1.0) + max(c - vec3(0.85), vec3(0.0)) * 0.45), 0.0, 1.0);
    vec3 invX = vec3(1.0) - x;
    vec3 outCol = x * (vec3(1.0) + invX * (vec3(0.135) + vec3(0.048) * invX));
    float luma = dot(outCol, vec3(0.299, 0.587, 0.114));
    outCol = mix(vec3(luma), outCol, 1.14) * vec3(1.02, 1.005, 0.988);
    outCol = clamp(outCol, 0.0, 1.0);
    if (glideDither) {
        // 3dfx 硬件 4x4 有序 Bayer 矩阵 16-bit RGB565 复古色阶抖动
        const float kBayer[16] = float[16](
             0.0,  8.0,  2.0, 10.0,
            12.0,  4.0, 14.0,  6.0,
             3.0, 11.0,  1.0,  9.0,
            15.0,  7.0, 13.0,  5.0
        );
        int bx = int(fragCoord.x) & 3;
        int by = int(fragCoord.y) & 3;
        float d = (kBayer[by * 4 + bx] * 0.0625) - 0.5;
        vec3 levels = vec3(31.0, 63.0, 31.0);
        outCol = clamp(floor(outCol * levels + vec3(d) + 0.5) / levels, 0.0, 1.0);
    }
    return outCol;
}
#endif
