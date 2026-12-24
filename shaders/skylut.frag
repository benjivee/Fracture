//SKY_SHARED
in vec2 vUV;
out vec4 oColor;
void main() {
    vec3 d = skyDir(vUV);
    vec3 c = skyRadiance(d, F.sun.xyz) * 20.0 + vec3(0.004, 0.006, 0.012);
    oColor = vec4(mix(c, F.cloud.rgb * (0.80 + 0.30 * max(d.y, 0.0)) * (d.y < 0.0 ? 0.6 : 1.0), F.cloud.w), 1.0);
}
