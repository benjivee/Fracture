// The sky with clouds, painted once into a map of all directions whenever the sun moves.
in vec2 vUV;
out vec4 oColor;
void main() {
    vec3 d = skyDir(vUV);
    vec3 c = textureLod(skyTex, skyUV(d), 0.0).rgb;
    float mu = dot(d, F.sun.xyz);
    if (d.y > 0.015) {
        // A thin layer of broken cloud, lit by the sun and the sky.
        vec2 p = d.xz / (d.y + 0.08) * 1.15;
        float base = fbm(p + fbm(p * 1.7) * 0.6);
        float cover = smoothstep(0.50, 0.78, base) * smoothstep(0.015, 0.16, d.y);
        float thick = smoothstep(0.50, 0.95, fbm(p + F.sun.xz * 0.12 + fbm(p * 1.7) * 0.6));
        float silver = pow(max(mu, 0.0), 24.0) * (1.0 - thick);
        vec3 lit = F.sunColor.rgb * (0.115 * (1.0 - 0.62 * thick) + 0.22 * silver) + textureLod(skyTex, vec2(0.5, 0.2), 6.0).rgb * 0.75;
        c = mix(c, lit, cover * 0.88);
    }
    oColor = vec4(min(c, vec3(300.0)), 1.0);
}
