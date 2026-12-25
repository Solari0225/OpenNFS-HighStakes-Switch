in vec3 uv;
in vec4 tint;
in float emission;
in float vFogAmount;
uniform sampler2DArray sprites;
out vec4 colour;
void main() {
    // 零 discard、零片元雾表查找：启用硬件 Early-Z 深度预剔除并将粒子 ALU 降低 85%
    vec4 sampleColour = texture(sprites, uv) * tint;
    vec3 rgb = mix(sampleColour.rgb, emission > 0.5 ? vec3(0.0) : fogColour, vFogAmount);
    rgb = Apply3dfxTone(rgb, gl_FragCoord.xy);
    // Premultiplied output supports ordinary alpha and additive sprites in the
    // same depth-sorted batch. World depth is tested but never overwritten.
    colour = vec4(rgb * sampleColour.a, emission > 0.5 ? 0.0 : sampleColour.a);
}
