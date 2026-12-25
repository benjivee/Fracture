// Light that both solid things and plants need.
float sunShadow(vec3 world, vec3 n, float ndl) {
    float dist = dot(world - F.cam.xyz, F.camFwd.xyz);
    int c = dist < F.splits.x ? 0 : dist < F.splits.y ? 1 : dist < F.splits.z ? 2 : 3;
    if (dist > F.splits.w) return 1.0;
    float texel = F.texel[c];
    if (c == 3) c = 4;
    vec3 p = world + n * texel * (1.2 + 2.2 * (1.0 - ndl));
    vec4 q = F.shadow[c] * vec4(p, 1.0);
    vec2 uv = q.xy * 0.5 + 0.5;
    if (any(greaterThan(abs(q.xy), vec2(0.995)))) return 1.0;
    float px = 1.0 / F.opts.w, spread = clamp(0.022 / texel, 1.0, 2.6);
    float ang = ign(gl_FragCoord.xy) * 6.2831853, sum = 0.0;
    mat2 r = mat2(cos(ang), sin(ang), -sin(ang), cos(ang));
    for (int i = 0; i < SHADOW_TAPS; ++i) {
        float t = float(i) * 2.3999632, m = sqrt((float(i) + 0.5) / float(SHADOW_TAPS));
        sum += texture(shadowMap, vec4(uv + r * vec2(cos(t), sin(t)) * m * spread * px, float(c), q.z * 0.5 + 0.5));
    }
    float fade = smoothstep(F.splits.w * 0.85, F.splits.w, dist);
    return mix(sum / float(SHADOW_TAPS), 1.0, fade);
}
vec3 skyLight(vec3 n) {
    vec3 r = F.sh[0].rgb * 0.282095 + F.sh[1].rgb * 0.488603 * n.y + F.sh[2].rgb * 0.488603 * n.z + F.sh[3].rgb * 0.488603 * n.x
           + F.sh[4].rgb * 1.092548 * n.x * n.y + F.sh[5].rgb * 1.092548 * n.y * n.z + F.sh[6].rgb * 0.315392 * (3.0 * n.z * n.z - 1.0)
           + F.sh[7].rgb * 1.092548 * n.x * n.z + F.sh[8].rgb * 0.546274 * (n.x * n.x - n.y * n.y);
    return max(r, vec3(0.0));
}
// Haze thickens with distance and thins with height.
vec4 haze(vec3 world) {
    vec3 ray = world - F.cam.xyz;
    float dist = length(ray), much = 1.0 - exp(-dist * haziness() * exp(-max(0.0, 0.5 * (world.y + F.cam.y)) * 0.03));
    vec3 air = textureLod(skyTex, skyUV(normalize(vec3(ray.x, abs(ray.y) * 0.3 + dist * 0.04, ray.z))), 2.5).rgb * airTint();
    if (F.air.x > 0.0) {
        air += vec3(0.35, 0.4, 0.5) * F.weather.x;
        much = 1.0 - (1.0 - much) * (1.0 - fogOver(ray));
    }
    return vec4(air, much);
}
vec3 hazed(vec3 c, vec3 world) { vec4 h = haze(world); return mix(c, h.rgb, h.a); }
