in vec2 vUV;
out vec4 oColor;
void main() {
    vec3 d = normalize(worldFromDepth(vUV, 0.999) - F.cam.xyz);
    vec3 c = textureLod(cloudTex, skyUV(d), 0.0).rgb * mix(vec3(1.0), airTint(), smoothstep(0.45, 0.0, abs(d.y)));
    c += F.sunColor.rgb * smoothstep(0.99994, 0.99997, dot(d, F.sun.xyz)) * 60.0 * step(0.0, d.y);
    c += vec3(0.7, 0.8, 1.0) * F.weather.x * (0.5 + 0.5 * texture(noiseTex, d.xz / (abs(d.y) + 0.2) * 0.2).r);
    // The country and the sea beyond the map, seen from the air. They lie a little below the ground of the map and are never reached.
    if (Pi.x > 0) d = vec3(0.0, -1.0, 0.0);                      // a map: every point is seen from straight above
    if (d.y < -0.0005) {
        float t = (max(F.cam.y, 1.0) + 3.0) / -d.y;
        vec3 p = Pi.x > 0 ? worldFromDepth(vUV, 0.999) : F.cam.xyz + d * t;
        vec3 above = textureLod(skyTex, skyUV(vec3(0.0, 1.0, 0.0)), 5.0).rgb, light = F.sunColor.rgb * max(F.sun.y, 0.0) / PI + above;
        vec3 far = textureLod(skyTex, skyUV(normalize(vec3(d.x, abs(d.y) * 0.3 + 0.04, d.z))), 2.5).rgb * airTint();
        float shore = p.z - 170.0 - 30.0 * (texture(noiseTex, p.xx * 0.0009).r - 0.5) * smoothstep(130.0, 300.0, abs(p.x - 219.0));
        vec2 field = floor(p.xz / vec2(74.0, 58.0));
        float patch_ = texture(noiseTex, p.xz * 0.0021).r, crop = fract(sin(dot(field, vec2(12.9898, 78.233))) * 43758.5453);
        vec3 grass = mix(vec3(0.060, 0.085, 0.030), vec3(0.115, 0.110, 0.045), crop) * (0.65 + 0.7 * patch_);
        grass = mix(grass, vec3(0.025, 0.045, 0.018), smoothstep(0.55, 0.62, patch_));           // woods
        grass = mix(grass, vec3(0.80, 0.83, 0.88), F.air.z * 0.9);
        float fres = 0.04 + 0.96 * pow(1.0 - clamp(-d.y, 0.0, 1.0), 5.0);
        vec3 land = grass * light, water = vec3(0.02, 0.07, 0.08) * light * 4.0 * (1.0 - fres) + far * fres;
        vec3 seen = mix(land, water, smoothstep(-0.6, 0.6, shore));
        float haze = 1.0 - exp(-t * haziness() * exp(-max(0.0, 0.5 * F.cam.y) * 0.03));
        c = mix(seen, far, max(haze, smoothstep(-0.02, 0.0, d.y)));
    }
    if (F.air.x > 0.0) c = mix(c, textureLod(skyTex, skyUV(normalize(vec3(d.x, abs(d.y) * 0.3 + 0.04, d.z))), 2.5).rgb * airTint() + vec3(0.35, 0.4, 0.5) * F.weather.x, fogOver(d * 600.0));
    oColor = vec4(c, 1.0);
}
