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
        if (length(spotlightColour[i]) < 0.001)
            continue;
        vec3 toSpotlight = spotlightPosition[i] - fragPosWorldSpace;
        float distSq = dot(toSpotlight, toSpotlight);
        // 距离超过 65m 早退，极省片元算力
        if (distSq > 4225.0) continue;
        float distance = sqrt(distSq);
        vec3 lightDir = toSpotlight / max(distance, 0.001);

        float theta = dot(lightDir, normalize(-spotlightDirection[i]));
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
        vec3 emission = texColour.rgb * nfsDataOut.rgb;
        // Additive surfaces fade into fog without adding the fog colour again.
        emission = ApplyTrackFog(emission, clipSpaceZ) - ApplyTrackFog(vec3(0), clipSpaceZ);
        color = vec4(emission, texColour.a * nfsDataOut.a);
        return;
    }
    // Blend with NFS vertex colour
    vec4 nfsColor = texColour * nfsDataOut;

    // Discard if low alpha, no need to blend
    if (nfsColor.a < 0.1 || texColour.a < 0.7) {
        discard;
    }

    vec3 unitNormal = normalize(surfaceNormal);
    vec3 unitVectorToCamera = normalize(cameraPosition - fragPosWorldSpace);

    // 1. 近中距非对称程序化微观材质细节（柔和无斜纹，40m 外平滑淡出杜绝远景闪烁）
    float detailFade = 1.0 - smoothstep(12.0, 40.0, clipSpaceZ);
    if (detailFade > 0.01) {
        float g1 = sin(fragPosWorldSpace.x * 9.73 + fragPosWorldSpace.z * 14.21);
        float g2 = sin(fragPosWorldSpace.x * 21.37 - fragPosWorldSpace.z * 16.83 + g1 * 1.3);
        float microGrain = (g1 * 0.45 + g2 * 0.55) * 0.026 * detailFade;
        nfsColor.rgb *= (1.0 + microGrain);
    }

    // 2. 路面/地表动态湿滑光泽与天空菲涅尔反射（零 pow 极速菲涅尔近似，雨夜尤为惊艳）
    float upMask = smoothstep(0.58, 0.94, unitNormal.y);
    float fresnelBase = 1.0 - max(dot(unitNormal, unitVectorToCamera), 0.0);
    float f2 = fresnelBase * fresnelBase;
    float roadFresnel = f2 * fresnelBase * (0.60 + 0.40 * fresnelBase);
    vec3 wetSkyGlow = vec3(0.0);
    if (roadWetness > 0.08 && upMask > 0.05) {
        vec3 skyTint = isNight ? vec3(0.18, 0.27, 0.46) : mix(vec3(0.55, 0.62, 0.74), fogColour * 1.15, fogEnabled ? 0.55 : 0.0);
        // 用 texColour 亮度做微变调制，让雨地水洼呈现出自然明暗斑驳质感
        float puddleMod = 0.62 + 0.58 * clamp(dot(texColour.rgb, vec3(0.3, 0.5, 0.2)), 0.0, 1.0);
        wetSkyGlow = skyTint * roadFresnel * roadWetness * upMask * puddleMod * (isNight ? 0.36 : 0.42);
    }

    vec3 headWetSpec = vec3(0.0);
    vec3 headlights = HeadlightContribution(unitNormal, unitVectorToCamera, roadWetness, headWetSpec);

    if (useClassic || glide3dfx) {
        // 3dfx Glide HD：保留原版顶点烘焙光照 + 温暖强车灯 + 湿滑路面微光泽与车灯倒影
        vec3 lit = nfsColor.rgb * 1.10
                 + texColour.rgb * headlights * 1.48
                 + wetSkyGlow * 0.65
                 + headWetSpec * 0.85;
        color = vec4(lit, 1.0);
    } else {
        // Modern 3D：基于屏幕导数的零成本隐式微凹凸浮雕 + 半球天光补光 + 湿滑镜面高光
        float texLuma = dot(texColour.rgb, vec3(0.299, 0.587, 0.114));
        vec3 bumpNormal = unitNormal;
        if (detailFade > 0.02) {
            vec3 dPdx = dFdx(fragPosWorldSpace);
            vec3 dPdy = dFdy(fragPosWorldSpace);
            float dLdx = dFdx(texLuma);
            float dLdy = dFdy(texLuma);
            vec3 grad = normalize(cross(dPdy, unitNormal) * dLdx + cross(unitNormal, dPdx) * dLdy + vec3(0.0001));
            bumpNormal = normalize(unitNormal - grad * (0.14 * detailFade));
        }

        vec3 totalDiffuse = vec3(0.0);
        vec3 totalSpecular = vec3(0.0);
        float shadow = useShadows ? ShadowCalculationWithBlending(fragPosWorldSpace, clipSpaceZ) : 0.0;
        float effReflectivity = reflectivity + roadWetness * upMask * 0.38;
        float effDamper = mix(shineDamper, 44.0, roadWetness * upMask);

        for (int i = 0; i < activeLightCount; ++i) {
            if (length(lightColour[i].rgb) < 0.001) continue;
            vec3 toLightVector = i == 0 ? lightPosition[i] : lightPosition[i] - fragPosWorldSpace;
            float distSq = dot(toLightVector, toLightVector);
            if (i > 0 && distSq > 6400.0) continue; // 80m 外点光源早退，守护 60 FPS
            float distance = sqrt(max(distSq, 0.0001));
            float attenFactor = i == 0 ? 1.0 : max(0.001, attenuation[i].x + attenuation[i].y * distance + attenuation[i].z * distSq);
            float visibility = i == 0 ? 1.0 - shadow : 1.0;
            vec3 unitLightVector = toLightVector / distance;
            // Diffuse + 极速 Blinn-Phong Specular（背面跳过高光，零 pow 累乘守护 1080p 60 FPS）
            float brightness = max(dot(bumpNormal, unitLightVector), 0.0);
            if (brightness <= 0.001) continue;
            vec3 energy = (visibility * lightColour[i].xyz) / attenFactor;
            totalDiffuse += brightness * energy;
            if (effReflectivity > 0.005) {
                vec3 halfVec = normalize(unitLightVector + unitVectorToCamera);
                float ndh = max(dot(bumpNormal, halfVec), 0.0);
                float s2 = ndh * ndh;
                float s4 = s2 * s2;
                float s8 = s4 * s4;
                float s16 = s8 * s8;
                float spec = mix(s8, s16 * s8, clamp((effDamper - 8.0) / 36.0, 0.0, 1.0));
                totalSpecular += spec * effReflectivity * energy;
            }
        }
        // 半球天光微补光，增强山体、建筑与路肩立体纵深感
        vec3 hemiTint = mix(vec3(0.92, 0.91, 0.90), isNight ? vec3(0.86, 0.93, 1.08) : vec3(1.04, 1.03, 1.00), clamp(bumpNormal.y * 0.5 + 0.5, 0.0, 1.0));
        float bakedFill = length(lightColour[0].rgb) > 0.001 ? 0.74 : 0.98;
        vec3 lighting = nfsColor.rgb * hemiTint * (bakedFill + totalDiffuse)
                      + totalSpecular
                      + headlights * texColour.rgb * 1.35
                      + wetSkyGlow
                      + headWetSpec;
        color = vec4(lighting, 1.0);
    }
    color.rgb = ApplyTrackFog(color.rgb, clipSpaceZ);
    color.rgb = Apply3dfxTone(color.rgb, gl_FragCoord.xy);
}
