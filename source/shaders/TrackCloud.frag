in vec2 cloudUV;
in vec2 cloudShade;
in float vFogAmount;
uniform sampler2D cloudTexture;
out vec4 colour;
void main() {
    colour = texture(cloudTexture, cloudUV) * vec4(vec3(cloudShade.x), cloudShade.y);
    colour.rgb = mix(colour.rgb, fogColour, vFogAmount);
    colour.rgb = Apply3dfxTone(colour.rgb, gl_FragCoord.xy);
}
