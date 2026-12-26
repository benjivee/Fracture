in vec2 vUV;
out vec4 oColor;
void main() {
    vec3 d = normalize(worldFromDepth(vUV, 0.999) - F.cam.xyz);
    vec3 c = textureLod(cloudTex, skyUV(d), 0.0).rgb * mix(vec3(1.0), airTint(), smoothstep(0.45, 0.0, abs(d.y)));
    c *= 1.0 + 0.30 * (1.0 - F.cloud.w) * smoothstep(0.0, 0.3, d.y) * smoothstep(0.0, 0.15, F.sun.y);          // thin haze that the sky image leaves out
    c += F.sunColor.rgb * smoothstep(0.99994, 0.99997, dot(d, F.sun.xyz)) * 60.0 * step(0.0, d.y);
    c += vec3(0.7, 0.8, 1.0) * F.weather.x * (0.5 + 0.5 * texture(noiseTex, d.xz / (abs(d.y) + 0.2) * 0.2).r);
    if (Pi.x == 0) c = mix(textureLod(skyTex, skyUV(normalize(vec3(d.x, 0.04, d.z))), 2.5).rgb * airTint(), c, smoothstep(0.0, 0.07, d.y));
    // Mountains far away, three ridges behind each other, everywhere but over the sea.
    if (Pi.x == 0 && d.y > -0.01 && d.y < 0.2) {
        vec3 air = textureLod(skyTex, skyUV(normalize(vec3(d.x, 0.04, d.z))), 2.5).rgb * airTint(), day = F.sunColor.rgb * max(F.sun.y, 0.0) / PI + textureLod(skyTex, vec2(0.5, 0.0), 5.0).rgb;
        float inland = smoothstep(0.10, -0.25, normalize(d.xz).y);
        for (int i = 0; i < 3; ++i) {
            float a = atan(d.x, -d.z) * (3.1 - 0.6 * float(i)) + float(i) * 7.3, k = float(i);
            float ridge = fbm(vec2(a * 2.2, k * 5.1)), top = (0.012 + (0.135 - 0.040 * k) * ridge * ridge) * inland, e = fwidth(d.y) * 1.2 + 1e-4;
            float in_ = smoothstep(top + e, top - e, d.y);
            float slope = fbm(vec2(a * 9.0, d.y * 60.0 + k * 3.0)), snow = smoothstep(0.045, 0.075, d.y + 0.03 * (slope - 0.5)) * (1.0 - F.sun.w);
            vec3 rock = mix(mix(vec3(0.045, 0.060, 0.035), vec3(0.17, 0.16, 0.15), smoothstep(0.02, 0.05, d.y)), vec3(0.55, 0.60, 0.68), snow) * (0.55 + 0.9 * slope);
            rock = mix(rock, vec3(0.42, 0.22, 0.13) * (0.6 + 0.8 * slope), F.sun.w);
            c = mix(c, mix(rock * day, air, 0.80 - 0.13 * k), in_ * inland);
        }
    }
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
        // Desert in the west, like on the map.
        float dry = smoothstep(120.0, -260.0, p.x + 260.0 * (texture(noiseTex, p.zz * 0.0007).r - 0.5));
        vec3 sand = mix(vec3(0.300, 0.195, 0.115), vec3(0.270, 0.120, 0.065), smoothstep(0.50, 0.66, patch_)) * (0.75 + 0.5 * texture(noiseTex, p.xz * 0.009).r);
        grass = mix(grass, sand, dry);
        grass = mix(grass, vec3(0.80, 0.83, 0.88), F.air.z * 0.9);
        float fres = 0.04 + 0.96 * pow(1.0 - clamp(-d.y, 0.0, 1.0), 5.0);
        vec3 land = grass * light, water = seaColor(1.0) * light * (1.0 - fres) + far * fres;
        vec3 seen = mix(land, water, smoothstep(-0.6, 0.6, shore));
        float haze = 1.0 - exp(-t * haziness() * exp(-max(0.0, 0.5 * F.cam.y) * 0.03));
        c = mix(seen, far, max(haze, smoothstep(-0.02, 0.0, d.y)));
    }
    if (F.air.x > 0.0) c = mix(c, textureLod(skyTex, skyUV(normalize(vec3(d.x, abs(d.y) * 0.3 + 0.04, d.z))), 2.5).rgb * airTint() + vec3(0.35, 0.4, 0.5) * F.weather.x, fogOver(d * 600.0));
    oColor = vec4(c, 1.0);
}
