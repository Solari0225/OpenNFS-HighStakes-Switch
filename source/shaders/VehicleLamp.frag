in vec2 lampUV;
in float fogDepth;
uniform vec3 lampColour;
out vec4 colour;
void main() {
    float d2 = dot(lampUV, lampUV);
    if (d2 >= 1.0) discard;
    // 白炽核心 + 柔和宽域辉光 + 微妙水平星芒（警灯与夜间车灯极具氛围感）
    float core = exp(-d2 * 16.0);
    float halo = exp(-d2 * 3.8) * (1.0 - d2);
    float streak = exp(-abs(lampUV.y) * 14.0 - abs(lampUV.x) * 2.2) * (1.0 - d2) * 0.42;
    vec3 col = lampColour * (halo * 0.95 + streak) + mix(lampColour, vec3(1.0), 0.55) * core * 0.90;
    // Additive light fades out in fog rather than adding the fog's own colour.
    vec3 fogged = ApplyTrackFog(col, fogDepth) - ApplyTrackFog(vec3(0.0), fogDepth);
    colour = vec4(max(fogged, vec3(0.0)), 1.0);
}
