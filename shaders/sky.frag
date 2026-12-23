in vec2 vUV;
out vec4 oColor;
void main() {
    vec3 d = normalize(worldFromDepth(vUV, 0.999) - F.cam.xyz);
    vec3 c = textureLod(cloudTex, skyUV(d), 0.0).rgb;
    c += F.sunColor.rgb * smoothstep(0.99994, 0.99997, dot(d, F.sun.xyz)) * 60.0 * step(0.0, d.y);
    oColor = vec4(c, 1.0);
}
