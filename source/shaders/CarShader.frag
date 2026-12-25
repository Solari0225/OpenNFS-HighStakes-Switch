// Interpolated values from the vertex shaders
in vec2 envUV;
in vec2 UV;

// Diffuse and Specular
in vec3 surfaceNormal;
in vec3 toLightVector[MAX_CAR_CONTRIB_LIGHTS];
in vec3 toCameraVector;

// CSM inputs
in vec3 fragPosWorldSpace;
in float clipSpaceZ;
in float vFogAmount;

flat in uint texIndex;
flat in uint polyFlag;

// Ouput data
out vec4 color;

// Values that stay constant for the whole mesh.
uniform sampler2DArray textureArray;
uniform sampler2D envMapTextureSampler;
uniform sampler2D carTextureSampler;
uniform sampler2DArrayShadow shadowMapArray;

uniform vec4 lightColour[MAX_CAR_CONTRIB_LIGHTS];
uniform vec3 attenuation[MAX_CAR_CONTRIB_LIGHTS];
uniform int activeLightCount;

uniform vec4 carColour;
uniform vec4 carSecondaryColour;
uniform vec4 carInteriorColour;
uniform vec4 carDriverColour;
uniform vec4 paintAlphaCodes;
uniform float shineDamper;
uniform float reflectivity;
uniform float envReflectivity;

uniform bool showroom;
uniform bool useShadows;
uniform bool multiTextured;
uniform bool polyFlagged;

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

void main(){
    vec4 carTexColor = multiTextured ? texture(textureArray, vec3(UV, texIndex)).rgba : texture(carTextureSampler, UV ).rgba;
    if (paintAlphaCodes.x >= 0.0) {
        // Imported palette selectors are material IDs, not opacity. Resolve
        // the nearest ID after filtering, retaining opaque and cut-out texels.
        float code = carTexColor.a * 255.0;
        float closest = min(code, 255.0 - code);
        int slot = -1;
        for (int i = 0; i < 4; ++i) {
            float distance = abs(code - paintAlphaCodes[i]);
            if (distance < closest) { closest = distance; slot = i; }
        }
        if (slot >= 0) {
            vec4 palette[4] = vec4[4](carColour, carSecondaryColour, carInteriorColour, carDriverColour);
            carTexColor.rgb *= palette[slot].rgb;
        } else if (code < 127.5) discard;
        carTexColor.a = 1.0;
    } else if (carTexColor.a < 0.35) {
        if (showroom) discard;
        color = vec4(0.0, 0.0, 0.0, 0.0);
        return;
    } else if ((carTexColor.a < 0.8 && carTexColor.a > 0.75)) {
        carTexColor = carTexColor * carSecondaryColour;
        if (carColour.a > 0.0f) {
            carTexColor.r = carTexColor.r / carSecondaryColour.a;
            carTexColor.g = carTexColor.g / carSecondaryColour.a;
            carTexColor.b = carTexColor.b / carSecondaryColour.a;
        }
    } else if (carTexColor.a < 0.75){
        carTexColor = carTexColor * carColour;
        if (carColour.a > 0.0f) {
            carTexColor.r = carTexColor.r / carColour.a;
            carTexColor.g = carTexColor.g / carColour.a;
            carTexColor.b = carTexColor.b / carColour.a;
        }
    }
    vec3 unitNormal = normalize(surfaceNormal);
    vec3 unitVectorToCamera = normalize(toCameraVector);

    float nDotV = max(dot(unitNormal, unitVectorToCamera), 0.0);
    // 物理 Schlick 菲涅尔清漆反光系数（零 pow 极速展开）：正面通透显本漆，侧掠角展现强烈镜面环境反射
    float f1 = 1.0 - nDotV;
    float f2 = f1 * f1;
    float fresnel = 0.08 + 0.92 * (f2 * f1 * (0.4 + 0.6 * f1));

    // 远距 LOD（> 45m 远车免逐像素球面反射 sqrt 与环境图采样，14 车同屏大幅省 GPU 且近中景 100% 满画质）
    bool highDetailCar = showroom || (clipSpaceZ < 45.0);
    vec3 envSample;
    if (highDetailCar) {
        vec3 envRefl = reflect(-unitVectorToCamera, unitNormal);
        float envInvM = 0.5 * inversesqrt(max(envRefl.x * envRefl.x + envRefl.y * envRefl.y + (envRefl.z + 1.0) * (envRefl.z + 1.0), 0.0001));
        vec2 pixelEnvUV = clamp(envRefl.xy * envInvM + 0.5, 0.002, 0.998);
        envSample = texture(envMapTextureSampler, pixelEnvUV).rgb;
    } else {
        envSample = isNight ? vec3(0.16, 0.22, 0.36) : vec3(0.62, 0.70, 0.82);
    }

    vec3 totalDiffuse = vec3(0.0);
    vec3 totalSpecular = vec3(0.0);
    vec3 clearcoatSpec = vec3(0.0);

    float shadow = (showroom || !useShadows) ? 0.0 : ShadowCalculationWithBlending(fragPosWorldSpace, clipSpaceZ);
    float baseRefl = showroom ? max(reflectivity, 0.65) : reflectivity;
    float damperMix = clamp((shineDamper - 16.0) / 24.0, 0.0, 1.0);

    // 0 号主光（太阳/展厅主灯）：完整双层清漆 96 次幂镜面高光
    if (activeLightCount > 0 && dot(lightColour[0].rgb, lightColour[0].rgb) > 0.000001) {
        vec3 lightVec = toLightVector[0];
        float distSq = dot(lightVec, lightVec);
        float invDist = inversesqrt(max(distSq, 0.000001));
        vec3 unitLightVector = lightVec * invDist;
        float attenFactor = showroom ? max(0.001, attenuation[0].x + attenuation[0].y * (distSq * invDist) + attenuation[0].z * distSq) : 1.0;
        float nDotL = dot(unitNormal, unitLightVector);
        float diffuseFactor = showroom ? max(nDotL, 0.0) : max(nDotL * 0.82 + 0.18, 0.0);
        vec3 lightEnergy = ((1.0 - shadow) * lightColour[0].xyz) / attenFactor;
        totalDiffuse += diffuseFactor * lightEnergy;
        if (nDotL > -0.15) {
            vec3 halfVec = normalize(unitLightVector + unitVectorToCamera);
            float nDotH = max(dot(unitNormal, halfVec), 0.0);
            float h2 = nDotH * nDotH;
            float h4 = h2 * h2;
            float h8 = h4 * h4;
            float h16 = h8 * h8;
            float h32 = h16 * h16;
            float baseSpec = showroom ? (h32 * h4) : mix(h16, h32, damperMix);
            totalSpecular += baseSpec * baseRefl * lightEnergy;
            if (highDetailCar) {
                clearcoatSpec += (h32 * h32 * h32) * lightEnergy;
            }
        }
    }

    // 次要点光源（附近路灯/红蓝警灯/展厅补光）：42m 外早退，省去双层 96 次幂 ALU
    for (int i = 1; i < activeLightCount; ++i) {
        if (dot(lightColour[i].rgb, lightColour[i].rgb) < 0.000001) continue;
        float distSq = dot(toLightVector[i], toLightVector[i]);
        if (!showroom && distSq > 1764.0) continue; // 42m 早退
        float invDist = inversesqrt(max(distSq, 0.000001));
        float distance = distSq * invDist;
        float attenFactor = max(0.001, attenuation[i].x + attenuation[i].y * distance + attenuation[i].z * distSq);
        vec3 unitLightVector = toLightVector[i] * invDist;
        float nDotL = dot(unitNormal, unitLightVector);
        float diffuseFactor = showroom ? max(nDotL, 0.0) : max(nDotL * 0.82 + 0.18, 0.0);
        vec3 lightEnergy = lightColour[i].xyz / attenFactor;
        totalDiffuse += diffuseFactor * lightEnergy;
        if (highDetailCar && nDotL > 0.0) {
            vec3 halfVec = normalize(unitLightVector + unitVectorToCamera);
            float nDotH = max(dot(unitNormal, halfVec), 0.0);
            float h2 = nDotH * nDotH;
            float h4 = h2 * h2;
            float h8 = h4 * h4;
            float h16 = h8 * h8;
            totalSpecular += h16 * baseRefl * lightEnergy;
        }
    }

    if (showroom) {
        // 展厅演播室级双层清漆高光与精准菲涅尔反射，让选车界面车身通透炫目
        vec3 hemiStudio = mix(vec3(0.20, 0.22, 0.26), vec3(0.42, 0.46, 0.54), unitNormal.y * 0.5 + 0.5);
        vec3 studioDiffuse = min(hemiStudio + totalDiffuse * 0.85, vec3(1.45));
        vec3 studioEnv = envReflectivity * envSample * (0.28 + 0.58 * fresnel);
        vec3 lit = studioDiffuse * carTexColor.rgb + totalSpecular * 0.95 + clearcoatSpec * 0.45 + studioEnv;
        color = vec4(lit / (vec3(1.0) + lit * 0.32), 1.0);
        return;
    }

    // 半球天空/路面环境补光（朝天受柔和天光，朝地受暖灰地面微反射，彻底消灭车身暗面死黑）
    float hemiMix = clamp(unitNormal.y * 0.5 + 0.5, 0.0, 1.0);
    bool hasSun = activeLightCount > 0 && dot(lightColour[0].rgb, lightColour[0].rgb) > 0.000001;
    vec3 skyFill = isNight ? vec3(0.16, 0.21, 0.34) : (hasSun ? vec3(0.46, 0.51, 0.60) : vec3(0.36, 0.39, 0.45));
    vec3 gndFill = isNight ? vec3(0.08, 0.09, 0.12) : vec3(0.17, 0.16, 0.15);
    vec3 hemiAmbient = mix(gndFill, skyFill, hemiMix);
    float envGain = max(envReflectivity, 0.20);

    if (glide3dfx) {
        // 3dfx Glide HD：招牌晶莹高反光清漆 + 温暖通透色阶 + Voodoo2 查表雾
        vec3 envTerm = envGain * envSample * (0.34 + 0.62 * fresnel) * (isNight ? 0.65 : 1.05);
        vec3 lighting = (hemiAmbient * 0.92 + totalDiffuse * 1.12) * carTexColor.rgb
                      + totalSpecular * 1.15
                      + clearcoatSpec * 0.42 * envGain
                      + envTerm;
        color = vec4(lighting, 1.0);
    } else {
        // Modern 3D：物理级双层清漆 + 强菲涅尔天空镜面反射 + 车身天光轮廓勾边
        vec3 skyRim = (isNight ? vec3(0.26, 0.36, 0.60) : vec3(0.68, 0.78, 0.94)) * fresnel * 0.26 * envGain;
        vec3 envTerm = envGain * envSample * (0.26 + 0.82 * fresnel) * (isNight ? 0.60 : 1.04) + skyRim;
        vec3 lighting = (hemiAmbient * 0.84 + totalDiffuse * 1.06) * carTexColor.rgb
                      + totalSpecular * 0.98
                      + clearcoatSpec * (0.64 + 0.35 * roadWetness) * envGain
                      + envTerm;
        color = vec4(lighting, 1.0);
    }
    color.rgb = mix(color.rgb, fogColour, vFogAmount);
    color.rgb = Apply3dfxTone(color.rgb, gl_FragCoord.xy);
}
