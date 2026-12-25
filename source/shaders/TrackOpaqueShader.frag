// 纯不透明赛道快速着色器（无 discard、无 additive 分支，100% 启用 Tegra X1 硬件 Early-Z / Hi-Z）
in vec2 UV;
flat in uint texIndex;
in vec4 nfsDataOut;
flat in uint debugDataOut;

// Diffuse and Specular
in vec3 surfaceNormal;

// CSM & Vertex Fog inputs
in vec3 fragPosWorldSpace;
in float clipSpaceZ;
in float vFogAmount;

// Output data
out vec4 color;

uniform bool useClassic;
uniform bool useShadows;

uniform sampler2DArray textureArray;
uniform sampler2DArrayShadow shadowMapArray;
uniform float ambientFactor;
uniform vec3 cameraPosition;
uniform vec3 lightPosition[MAX_TRACK_CONTRIB_LIGHTS];
uniform vec4 lightColour[MAX_TRACK_CONTRIB_LIGHTS];
uniform vec3 attenuation[MAX_TRACK_CONTRIB_LIGHTS];
uniform int activeLightCount;
uniform vec3 spotlightPosition[MAX_SPOTLIGHTS];
uniform vec3 spotlightColour[MAX_SPOTLIGHTS];
uniform vec3 spotlightDirection[MAX_SPOTLIGHTS];
uniform float spotlightInnerCutOff[MAX_SPOTLIGHTS];
uniform float spotlightOuterCutOff[MAX_SPOTLIGHTS];
uniform int activeSpotlightCount;
uniform float shineDamper;
uniform float reflectivity;

// CSM uniforms
uniform mat4 lightSpaceMatrices[CSM_NUM_CASCADES];
uniform float cascadePlaneDistances[CSM_NUM_CASCADES];

int SelectCascade(float depth) {
    for (int i = 0; i < CSM_NUM_CASCADES; ++i) {
        if (depth < cascadePlaneDistances[i]) {
            return i;
        }
    }
    return CSM_NUM_CASCADES - 1;
}

float ShadowCalculationCSM(int cascadeIndex, vec3 worldPos) {
    vec4 lightSpacePos = lightSpaceMatrices[cascadeIndex] * vec4(worldPos, 1.0);
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (any(lessThan(projCoords, vec3(0.0))) || any(greaterThan(projCoords, vec3(1.0)))) {
        return 0.0;
    }
    float bias = 0.0005 * float(cascadeIndex + 1);
    float currentDepth = projCoords.z - bias;
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMapArray, 0).xy);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 offset = vec2(x, y) * texelSize;
            shadow += texture(shadowMapArray, vec4(projCoords.xy + offset, float(cascadeIndex), currentDepth));
        }
    }
    shadow /= 9.0;
    return 1.0 - shadow;
}

float ShadowCalculationWithBlending(vec3 worldPos, float viewDepth) {
    if (viewDepth >= cascadePlaneDistances[CSM_NUM_CASCADES - 1]) return 0.0;
    int cascadeIndex = SelectCascade(viewDepth);
    float shadow = ShadowCalculationCSM(cascadeIndex, worldPos);
    if (cascadeIndex < CSM_NUM_CASCADES - 1) {
        float blendStart = cascadePlaneDistances[cascadeIndex] - 5.0;
        if (viewDepth > blendStart) {
            float blendFactor = smoothstep(0.0, 1.0, (viewDepth - blendStart) / 5.0);
            float nextShadow = ShadowCalculationCSM(cascadeIndex + 1, worldPos);
            shadow = mix(shadow, nextShadow, blendFactor);
        }
    }
    float fade = 1.0 - smoothstep(cascadePlaneDistances[CSM_NUM_CASCADES - 1] * .85, cascadePlaneDistances[CSM_NUM_CASCADES - 1], viewDepth);
    return shadow * fade;
}

vec3 HeadlightContribution(vec3 unitNormal, vec3 viewDir, float wetness, out vec3 wetSpecOut) {
    wetSpecOut = vec3(0.0);
    if (activeSpotlightCount <= 0) return vec3(0.0);
    vec3 spotlightContribution = vec3(0.0);
    float upMask = smoothstep(0.55, 0.92, unitNormal.y);
    for (int i = 0; i < activeSpotlightCount; ++i) {
        if (dot(spotlightColour[i], spotlightColour[i]) < 0.000001)
            continue;
        vec3 toSpotlight = spotlightPosition[i] - fragPosWorldSpace;
        float distSq = dot(toSpotlight, toSpotlight);
        if (distSq > 4225.0) continue;
        float distance = sqrt(distSq);
        vec3 lightDir = toSpotlight / max(distance, 0.001);

        float theta = dot(lightDir, -spotlightDirection[i]);
        float epsilon = max(spotlightInnerCutOff[i] - spotlightOuterCutOff[i], 0.01);
        float intensity = smoothstep(0.0, 1.0, clamp((theta - spotlightOuterCutOff[i]) / epsilon, 0.0, 1.0));
        if (intensity <= 0.001) continue;

        float atten = 1.0 / (1.0 + 0.055 * distance + 0.018 * distSq);
        vec3 warmBeam = spotlightColour[i] * vec3(1.06, 0.98, 0.86);
        spotlightContribution += intensity * atten * warmBeam;

        if (wetness > 0.08 && upMask > 0.05) {
            vec3 h = normalize(lightDir + viewDir);
            float ndh = max(dot(unitNormal, h), 0.0);
            float s2 = ndh * ndh;
            float s4 = s2 * s2;
            float s16 = s4 * s4;
            float spec = mix(s16, s16 * s4 * s2, wetness);
            wetSpecOut += intensity * atten * spec * wetness * upMask * warmBeam * 1.50;
        }
    }
    return spotlightContribution;
}

void main() {
    vec3 texRgb = texture(textureArray, vec3(UV, texIndex)).rgb;
    vec3 nfsRgb = texRgb * nfsDataOut.rgb;

    if (useClassic || glide3dfx) {
        vec3 lit = nfsRgb * 1.10;
        if (roadWetness > 0.20 || activeSpotlightCount > 0) {
            vec3 unitNormal = normalize(surfaceNormal);
            vec3 unitVectorToCamera = normalize(cameraPosition - fragPosWorldSpace);
            vec3 headWetSpec = vec3(0.0);
            vec3 headlights = HeadlightContribution(unitNormal, unitVectorToCamera, roadWetness, headWetSpec);
            vec3 wetSkyGlow = vec3(0.0);
            if (roadWetness > 0.20) {
                float upMask = smoothstep(0.58, 0.94, unitNormal.y);
                if (upMask > 0.05) {
                    float fresnelBase = 1.0 - max(dot(unitNormal, unitVectorToCamera), 0.0);
                    float f2 = fresnelBase * fresnelBase;
                    float roadFresnel = f2 * fresnelBase * (0.60 + 0.40 * fresnelBase);
                    vec3 skyTint = isNight ? vec3(0.18, 0.27, 0.46) : mix(vec3(0.55, 0.62, 0.74), fogColour * 1.15, fogEnabled ? 0.55 : 0.0);
                    float puddleMod = 0.62 + 0.58 * clamp(dot(texRgb, vec3(0.3, 0.5, 0.2)), 0.0, 1.0);
                    wetSkyGlow = skyTint * roadFresnel * roadWetness * upMask * puddleMod * (isNight ? 0.36 : 0.42);
                }
            }
            lit += texRgb * headlights * 1.48 + wetSkyGlow * 0.65 + headWetSpec * 0.85;
        }
        color = vec4(lit, 1.0);
    } else {
        vec3 unitNormal = normalize(surfaceNormal);
        vec3 unitVectorToCamera = normalize(cameraPosition - fragPosWorldSpace);

        float detailFade = 1.0 - smoothstep(12.0, 40.0, clipSpaceZ);
        if (detailFade > 0.01) {
            vec2 gp = fract(fragPosWorldSpace.xz * vec2(1.55, 2.27));
            float tri = abs(gp.x - 0.5) + abs(gp.y - 0.5) - 0.5;
            nfsRgb *= (1.0 + tri * 0.036 * detailFade);
        }

        float upMask = smoothstep(0.58, 0.94, unitNormal.y);
        vec3 wetSkyGlow = vec3(0.0);
        if (roadWetness > 0.08 && upMask > 0.05) {
            float fresnelBase = 1.0 - max(dot(unitNormal, unitVectorToCamera), 0.0);
            float f2 = fresnelBase * fresnelBase;
            float roadFresnel = f2 * fresnelBase * (0.60 + 0.40 * fresnelBase);
            vec3 skyTint = isNight ? vec3(0.18, 0.27, 0.46) : mix(vec3(0.55, 0.62, 0.74), fogColour * 1.15, fogEnabled ? 0.55 : 0.0);
            float puddleMod = 0.62 + 0.58 * clamp(dot(texRgb, vec3(0.3, 0.5, 0.2)), 0.0, 1.0);
            wetSkyGlow = skyTint * roadFresnel * roadWetness * upMask * puddleMod * (isNight ? 0.36 : 0.42);
        }

        vec3 headWetSpec = vec3(0.0);
        vec3 headlights = HeadlightContribution(unitNormal, unitVectorToCamera, roadWetness, headWetSpec);

        // 移除高耗且易闪的每像素 dFdx/dFdy 导数叉乘凹凸，改用零 SFU 纯 FMA 柏油微颗粒 + 立体半球天光，
        // 既大幅降低 Switch GPU 片元算力，又彻底消灭低清路面斜视角像素闪烁！
        vec3 totalDiffuse = vec3(0.0);
        vec3 totalSpecular = vec3(0.0);
        float shadow = useShadows ? ShadowCalculationWithBlending(fragPosWorldSpace, clipSpaceZ) : 0.0;
        float effReflectivity = reflectivity + (0.045 + roadWetness * 0.38) * upMask;
        float effDamper = mix(shineDamper, 44.0, roadWetness * upMask);
        float specBlend = clamp((effDamper - 8.0) / 36.0, 0.0, 1.0);

        // 0 号主太阳/月光独立快速路径（CPU 已预归一化，免 sqrt 与衰减除法）
        bool hasSun = activeLightCount > 0 && dot(lightColour[0].rgb, lightColour[0].rgb) > 0.000001;
        if (hasSun) {
            vec3 sunDir = lightPosition[0];
            float brightness = max(dot(unitNormal, sunDir), 0.0);
            if (brightness > 0.001) {
                vec3 sunEnergy = (1.0 - shadow) * lightColour[0].xyz;
                totalDiffuse += brightness * sunEnergy;
                if (effReflectivity > 0.005) {
                    vec3 halfVec = normalize(sunDir + unitVectorToCamera);
                    float ndh = max(dot(unitNormal, halfVec), 0.0);
                    float s2 = ndh * ndh;
                    float s4 = s2 * s2;
                    float s8 = s4 * s4;
                    float s16 = s8 * s8;
                    float spec = mix(s8, s16 * s8, specBlend);
                    totalSpecular += spec * effReflectivity * sunEnergy;
                }
            }
        }

        // 次要点光源（路灯/尾灯/警灯）：55m 早退，晴天干路免算点光高光，雨夜保留湿路点光倒影
        bool pointSpecOn = (roadWetness > 0.12 || isNight) && effReflectivity > 0.02;
        for (int i = 1; i < activeLightCount; ++i) {
            vec3 toLightVector = lightPosition[i] - fragPosWorldSpace;
            float distSq = dot(toLightVector, toLightVector);
            if (distSq > 3025.0) continue; // 55m 外早退
            float invDist = inversesqrt(max(distSq, 0.0001));
            float distance = distSq * invDist;
            vec3 unitLightVector = toLightVector * invDist;
            float brightness = max(dot(unitNormal, unitLightVector), 0.0);
            if (brightness <= 0.001) continue;
            float attenFactor = max(0.001, attenuation[i].x + attenuation[i].y * distance + attenuation[i].z * distSq);
            vec3 energy = lightColour[i].xyz / attenFactor;
            totalDiffuse += brightness * energy;
            if (pointSpecOn) {
                vec3 halfVec = normalize(unitLightVector + unitVectorToCamera);
                float ndh = max(dot(unitNormal, halfVec), 0.0);
                float s2 = ndh * ndh;
                float s4 = s2 * s2;
                float s8 = s4 * s4;
                totalSpecular += (s8 * s8) * effReflectivity * energy;
            }
        }

        // 强化大气半球天光层次：背阴坡面柔和冷天光、向阳路面温暖通透，立体纵深感拉满
        vec3 hemiTint = mix(isNight ? vec3(0.84, 0.88, 0.96) : vec3(0.89, 0.91, 0.95),
                            isNight ? vec3(0.86, 0.94, 1.10) : vec3(1.06, 1.04, 1.00),
                            clamp(unitNormal.y * 0.5 + 0.5, 0.0, 1.0));
        float bakedFill = hasSun ? 0.72 : 0.98;
        vec3 lighting = nfsRgb * hemiTint * (bakedFill + totalDiffuse)
                      + totalSpecular
                      + headlights * texRgb * 1.38
                      + wetSkyGlow
                      + headWetSpec;
        color = vec4(lighting, 1.0);
    }
    color.rgb = mix(color.rgb, fogColour, vFogAmount);
    color.rgb = Apply3dfxTone(color.rgb, gl_FragCoord.xy);
}
