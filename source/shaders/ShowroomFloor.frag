in vec2 screen;
out vec4 color;
uniform mat4 inverseViewProjection;
uniform vec3 eye;
uniform float floorHeight;
uniform vec4 footprint;
void main() {
    vec4 farPoint = inverseViewProjection * vec4(screen, 1.0, 1.0);
    vec3 ray = normalize(farPoint.xyz / farPoint.w - eye);
    if (abs(ray.y) < 1e-5) {
        discard;
    }
    float t = (floorHeight - eye.y) / ray.y;
    if (t <= 0.0 || t > 200.0) {
        discard;
    }
    vec3 p = eye + ray * t;
    float r = length(p.xz);
    // 1999 原版科技蓝全息双环旋转展台 + 柔和车底椭圆形接触阴影（纯乘法替代 pow 避免负底数 GLSL UB）
    float disc = exp(-r * r * 0.055);
    float dOuter = (r - 2.95) * 4.8;
    float dInner = (r - 2.25) * 6.5;
    float outerRing = exp(-(dOuter * dOuter));
    float innerRing = exp(-(dInner * dInner));
    float angle = atan(p.z, p.x);
    float ticks = 0.72 + 0.28 * smoothstep(0.4, 0.9, cos(angle * 24.0));
    vec2 shadowPosition = (p.xz - footprint.xy) / max(footprint.zw, vec2(1e-4));
    float shadow = exp(-dot(shadowPosition, shadowPosition) * 1.45);
    float ringGlow = (outerRing * 0.52 + innerRing * 0.26) * ticks;
    float glowAlpha = clamp(disc * 0.44 + ringGlow, 0.0, 0.78);
    float shadowAlpha = shadow * 0.84;
    float alpha = clamp(max(glowAlpha, shadowAlpha), 0.0, 0.90);
    if (alpha < 0.01) {
        discard;
    }
    vec3 discColor = vec3(0.08, 0.22, 0.48);
    vec3 ringColor = vec3(0.32, 0.72, 1.00);
    vec3 stageColor = mix(discColor, ringColor, clamp(ringGlow * 1.65, 0.0, 1.0));
    vec3 shadowColor = vec3(0.01, 0.02, 0.05);
    vec3 col = mix(stageColor, shadowColor, clamp(shadow * 1.18, 0.0, 1.0));
    color = vec4(col, alpha);
}
