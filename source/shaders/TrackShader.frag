// Interpolated values from the vertex shaders
in vec2 UV;
flat in uint texIndex;
in vec4 nfsDataOut;
flat in uint debugDataOut;

// Diffuse and Specular
in vec3 surfaceNormal;

// CSM inputs
in vec3 fragPosWorldSpace;
in float clipSpaceZ;
in float vFogAmount;

// Ouput data
out vec4 color;

uniform bool useClassic;
uniform bool useShadows;
uniform bool additiveGeometry;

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

// Select cascade based on view-space depth
int SelectCascade(float depth) {
    for (int i = 0; i < CSM_NUM_CASCADES; ++i) {
        if (depth < cascadePlaneDistances[i]) {
            return i;
        }
    }
    return CSM_NUM_CASCADES - 1;
}

// Calculate shadow with PCF for a specific cascade
float ShadowCalculationCSM(int cascadeIndex, vec3 worldPos) {
    // Transform to light space for selected cascade
    vec4 lightSpacePos = lightSpaceMatrices[cascadeIndex] * vec4(worldPos, 1.0);

    // Perspective divide
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;

    // Transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;

    // Check if outside shadow map
    if (any(lessThan(projCoords, vec3(0.0))) || any(greaterThan(projCoords, vec3(1.0)))) {
        return 0.0;
    }

    // Dynamic bias based on cascade (larger cascades need larger bias)
    float bias = 0.0005 * float(cascadeIndex + 1);
    float currentDepth = projCoords.z - bias;

    // 3x3 PCF with hardware shadow comparison
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMapArray, 0).xy);

    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 offset = vec2(x, y) * texelSize;
            shadow += texture(shadowMapArray, vec4(projCoords.xy + offset, float(cascadeIndex), currentDepth));
        }
    }
    shadow /= 9.0;

    return 1.0 - shadow;  // Return shadow amount (0 = no shadow, 1 = full shadow)
}

// Calculate shadow with cascade blending for smooth transitions
float ShadowCalculationWithBlending(vec3 worldPos, float viewDepth) {
    if (viewDepth >= cascadePlaneDistances[CSM_NUM_CASCADES - 1]) return 0.0;
    int cascadeIndex = SelectCascade(viewDepth);
    float shadow = ShadowCalculationCSM(cascadeIndex, worldPos);

    // Blend between cascades at boundaries
    if (cascadeIndex < CSM_NUM_CASCADES - 1) {
        float blendStart = cascadePlaneDistances[cascadeIndex] - 5.0;  // Start blending 5 units before boundary

        if (viewDepth > blendStart) {
            float blendFactor = (viewDepth - blendStart) / 5.0;
            blendFactor = smoothstep(0.0, 1.0, blendFactor);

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
        // 距离超过 65m 早退，极省片元算力
        if (distSq > 4225.0) continue;
        float distance = sqrt(distSq);
        vec3 lightDir = toSpotlight / max(distance, 0.001);

        // spotlightDirection 已在 CPU 端预归一化，消除每像素每灯一次 rsqrt
        float theta = dot(lightDir, -spotlightDirection[i]);
        float epsilon = max(spotlightInnerCutOff[i] - spotlightOuterCutOff[i], 0.01);
        float intensity = smoothstep(0.0, 1.0, clamp((theta - spotlightOuterCutOff[i]) / epsilon, 0.0, 1.0));
        if (intensity <= 0.001) continue;

        float atten = 1.0 / (1.0 + 0.055 * distance + 0.018 * distSq);
        // 温暖卤素车灯色温，夜间与雨天路面照明真实感极强
        vec3 warmBeam = spotlightColour[i] * vec3(1.06, 0.98, 0.86);
        spotlightContribution += intensity * atten * warmBeam;

        // 路面湿滑镜面光柱倒影（雨夜尤为惊艳，零 pow 极速平方累乘）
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

void main(){
    // Get NFS texture colour
    vec4 texColour = texture(textureArray, vec3(UV, texIndex)).rgba;
    if (additiveGeometry) {
        // Light shafts retain authored colour without direct lighting or
        // shadows. Black contributes no light and never occludes the scene.
        vec3 emission = texColour.rgb * nfsDataOut.rgb * (1.0 - vFogAmount);
        color = vec4(emission, texColour.a * nfsDataOut.a);
        return;
    }
    // Blend with NFS vertex colour
    vec4 nfsColor = texColour * nfsDataOut;

    // Discard if low alpha, no need to blend
    if (nfsColor.a < 0.1 || texColour.a < 0.7) {
        discard;
    }

    if (useClassic || glide3dfx) {
        // 3dfx Glide HD：晴天无大灯时零 normalize/零 SFU 极速通道；雨夜或开大灯时自动激活湿滑反射与温暖卤素车灯
        vec3 lit = nfsColor.rgb * 1.10;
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
                    float puddleMod = 0.62 + 0.58 * clamp(dot(texColour.rgb, vec3(0.3, 0.5, 0.2)), 0.0, 1.0);
                    wetSkyGlow = skyTint * roadFresnel * roadWetness * upMask * puddleMod * (isNight ? 0.36 : 0.42);
                }
            }
            lit += texColour.rgb * headlights * 1.48 + wetSkyGlow * 0.65 + headWetSpec * 0.85;
        }
        color = vec4(lit, 1.0);
    } else {
        vec3 unitNormal = normalize(surfaceNormal);
        vec3 unitVectorToCamera = normalize(cameraPosition - fragPosWorldSpace);

        // 1. 近中距零 sin 程序化微颗粒（纯 FMA，40m 外平滑淡出）
        float detailFade = 1.0 - smoothstep(12.0, 40.0, clipSpaceZ);
        if (detailFade > 0.01) {
            vec2 gp = fract(fragPosWorldSpace.xz * vec2(1.55, 2.27));
            float tri = abs(gp.x - 0.5) + abs(gp.y - 0.5) - 0.5;
            nfsColor.rgb *= (1.0 + tri * 0.036 * detailFade);
        }

        // 2. 路面/地表动态湿滑光泽与天空菲涅尔反射
        float upMask = smoothstep(0.58, 0.94, unitNormal.y);
        vec3 wetSkyGlow = vec3(0.0);
        if (roadWetness > 0.08 && upMask > 0.05) {
            float fresnelBase = 1.0 - max(dot(unitNormal, unitVectorToCamera), 0.0);
            float f2 = fresnelBase * fresnelBase;
            float roadFresnel = f2 * fresnelBase * (0.60 + 0.40 * fresnelBase);
            vec3 skyTint = isNight ? vec3(0.18, 0.27, 0.46) : mix(vec3(0.55, 0.62, 0.74), fogColour * 1.15, fogEnabled ? 0.55 : 0.0);
            float puddleMod = 0.62 + 0.58 * clamp(dot(texColour.rgb, vec3(0.3, 0.5, 0.2)), 0.0, 1.0);
            wetSkyGlow = skyTint * roadFresnel * roadWetness * upMask * puddleMod * (isNight ? 0.36 : 0.42);
        }

        vec3 headWetSpec = vec3(0.0);
        vec3 headlights = HeadlightContribution(unitNormal, unitVectorToCamera, roadWetness, headWetSpec);

        // 镂空赛道片元（树叶/围栏/指示牌）：去除每像素 dFdx/dFdy 导数叉乘，主太阳光独立零 sqrt 快速路径
        vec3 totalDiffuse = vec3(0.0);
        vec3 totalSpecular = vec3(0.0);
        float shadow = useShadows ? ShadowCalculationWithBlending(fragPosWorldSpace, clipSpaceZ) : 0.0;
        float effReflectivity = reflectivity + roadWetness * upMask * 0.34;
        float effDamper = mix(shineDamper, 44.0, roadWetness * upMask);
        float specBlend = clamp((effDamper - 8.0) / 36.0, 0.0, 1.0);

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

        for (int i = 1; i < activeLightCount; ++i) {
            vec3 toLightVector = lightPosition[i] - fragPosWorldSpace;
            float distSq = dot(toLightVector, toLightVector);
            if (distSq > 3025.0) continue; // 55m 外点光源早退
            float invDist = inversesqrt(max(distSq, 0.0001));
            float distance = distSq * invDist;
            vec3 unitLightVector = toLightVector * invDist;
            float brightness = max(dot(unitNormal, unitLightVector), 0.0);
            if (brightness <= 0.001) continue;
            float attenFactor = max(0.001, attenuation[i].x + attenuation[i].y * distance + attenuation[i].z * distSq);
            totalDiffuse += brightness * (lightColour[i].xyz / attenFactor);
        }

        vec3 hemiTint = mix(isNight ? vec3(0.84, 0.88, 0.96) : vec3(0.89, 0.91, 0.95),
                            isNight ? vec3(0.86, 0.94, 1.10) : vec3(1.06, 1.04, 1.00),
                            clamp(unitNormal.y * 0.5 + 0.5, 0.0, 1.0));
        float bakedFill = hasSun ? 0.72 : 0.98;
        vec3 lighting = nfsColor.rgb * hemiTint * (bakedFill + totalDiffuse)
                      + totalSpecular
                      + headlights * texColour.rgb * 1.38
                      + wetSkyGlow
                      + headWetSpec;
        color = vec4(lighting, 1.0);
    }
    color.rgb = mix(color.rgb, fogColour, vFogAmount);
    color.rgb = Apply3dfxTone(color.rgb, gl_FragCoord.xy);
}
