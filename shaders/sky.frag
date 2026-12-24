in vec2 vUV;
out vec4 oColor;
void main() {
    vec3 d = normalize(worldFromDepth(vUV, 0.999) - F.cam.xyz);
    vec3 c = textureLod(cloudTex, skyUV(d), 0.0).rgb;
    c += F.sunColor.rgb * smoothstep(0.99994, 0.99997, dot(d, F.sun.xyz)) * 60.0 * step(0.0, d.y);
    c += vec3(0.7, 0.8, 1.0) * F.weather.x * (0.5 + 0.5 * texture(noiseTex, d.xz / (abs(d.y) + 0.2) * 0.2).r);
    if (F.air.x > 0.0) c = mix(c, textureLod(skyTex, skyUV(normalize(vec3(d.x, abs(d.y) * 0.3 + 0.04, d.z))), 2.5).rgb + vec3(0.35, 0.4, 0.5) * F.weather.x, fogOver(d * 600.0));
    oColor = vec4(c, 1.0);
}
