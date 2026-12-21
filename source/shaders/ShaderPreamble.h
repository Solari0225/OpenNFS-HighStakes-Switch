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

vec3 ApplyTrackFog(vec3 inputColour, float depth) {
    if (!fogEnabled) return inputColour;
    // The original 3dfx Voodoo2 Glide table uses four reciprocal-depth intervals per power of two.
    // fogDistanceScale lets the player choose between authentic 3dfx Classic fog and HD Widescreen fog.
    float distScale = fogDistanceScale > 0.001 ? fogDistanceScale : 0.35;
    float w = max(depth * distScale, 1.0);
    float exponent = floor(log2(w));
    float coordinate = clamp(exponent * 4.0 + 8.0 - 8.0 * exp2(exponent) / w, 0.0, 63.0);
    int index = int(floor(coordinate));
    float amount = mix(fogTable[index], fogTable[min(index + 1, 63)], fract(coordinate));
    return mix(inputColour, fogColour, amount);
}

vec3 AcesFilmic(vec3 x) {
    // 电影级 ACES Filmic 曲线：高光顺滑不死白，暗部扎实有层次（极低 ALU 开销）
    vec3 v = max(x, vec3(0.0));
    return clamp((v * (2.51 * v + 0.03)) / (v * (2.43 * v + 0.59) + 0.14), 0.0, 1.0);
}

vec3 Apply3dfxTone(vec3 c, vec2 fragCoord) {
    if (!glide3dfx) {
        // Modern 3D 高清电影感管线：温和 ACES 色调映射 + 自然色彩微饱和
        vec3 mapped = AcesFilmic(c * 1.16);
        float luma = dot(mapped, vec3(0.299, 0.587, 0.114));
        mapped = mix(vec3(luma), mapped, 1.09);
        return clamp(mapped, 0.0, 1.0);
    }
    // 3dfx Voodoo2/Voodoo3 招牌 22-bit 温暖通透 Gamma 曲线 + 轻微黑位收紧杜绝灰蒙感
    vec3 softHi = c / (vec3(1.0) + max(c - vec3(0.85), vec3(0.0)) * 0.45);
    vec3 outCol = pow(clamp(softHi, 0.0, 1.0), vec3(0.91));
    float luma = dot(outCol, vec3(0.299, 0.587, 0.114));
    outCol = mix(vec3(luma), outCol, 1.14);
    outCol *= vec3(1.02, 1.005, 0.988);
    outCol = clamp(outCol, 0.0, 1.0);
    if (glideDither) {
        // 3dfx 硬件 4x4 有序 Bayer 矩阵 16-bit RGB565 复古色阶抖动（常量数组无分支索引）
        const float kBayer[16] = float[16](
             0.0,  8.0,  2.0, 10.0,
            12.0,  4.0, 14.0,  6.0,
             3.0, 11.0,  1.0,  9.0,
            15.0,  7.0, 13.0,  5.0
        );
        int bx = int(mod(floor(fragCoord.x), 4.0));
        int by = int(mod(floor(fragCoord.y), 4.0));
        float d = (kBayer[by * 4 + bx] / 16.0) - 0.5;
        vec3 levels = vec3(31.0, 63.0, 31.0);
        outCol = clamp(floor(outCol * levels + vec3(d) + 0.5) / levels, 0.0, 1.0);
    }
    return outCol;
}
#endif
