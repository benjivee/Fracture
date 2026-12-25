in vec3 vWorld;
in vec3 vNormal;
in vec3 vLocal;
in vec3 vLocalN;
flat in vec4 vRot, vSize, vTint, vMisc;
flat in float vRound;
in float vFoam;
out vec4 oColor;

float sunShadow(vec3 world, vec3 n, float ndl) {
    float dist = dot(world - F.cam.xyz, F.camFwd.xyz);
    int c = dist < F.splits.x ? 0 : dist < F.splits.y ? 1 : 2;
    if (dist > F.splits.z) return 1.0;
    float texel = F.texel[c];
    vec3 p = world + n * texel * (1.2 + 2.2 * (1.0 - ndl));
    vec4 q = F.shadow[c] * vec4(p, 1.0);
    vec2 uv = q.xy * 0.5 + 0.5;
    float px = 1.0 / F.opts.w, spread = clamp(0.022 / texel, 1.0, 2.6);
    float ang = ign(gl_FragCoord.xy) * 6.2831853, sum = 0.0;
    mat2 r = mat2(cos(ang), sin(ang), -sin(ang), cos(ang));
    for (int i = 0; i < SHADOW_TAPS; ++i) {
        float t = float(i) * 2.3999632, m = sqrt((float(i) + 0.5) / float(SHADOW_TAPS));
        sum += texture(shadowMap, vec4(uv + r * vec2(cos(t), sin(t)) * m * spread * px, float(c), q.z * 0.5 + 0.5));
    }
    float fade = smoothstep(F.splits.z * 0.85, F.splits.z, dist);
    return mix(sum / float(SHADOW_TAPS), 1.0, fade);
}
vec3 skyLight(vec3 n) {
    vec3 r = F.sh[0].rgb * 0.282095 + F.sh[1].rgb * 0.488603 * n.y + F.sh[2].rgb * 0.488603 * n.z + F.sh[3].rgb * 0.488603 * n.x
           + F.sh[4].rgb * 1.092548 * n.x * n.y + F.sh[5].rgb * 1.092548 * n.y * n.z + F.sh[6].rgb * 0.315392 * (3.0 * n.z * n.z - 1.0)
           + F.sh[7].rgb * 1.092548 * n.x * n.z + F.sh[8].rgb * 0.546274 * (n.x * n.x - n.y * n.y);
    return max(r, vec3(0.0));
}
void addAxis(float w, vec2 uv, vec2 dx, vec2 dy, vec3 T, vec3 B, float layer, inout vec4 alb, inout vec4 det, inout vec3 bump) {
    if (w < 0.01) return;
    vec4 d = textureGrad(detailTex, vec3(uv, layer), dx, dy);
    vec4 a = textureGrad(albedoTex, vec3(uv, layer), dx, dy);
    alb += vec4(a.rgb * a.rgb, a.a) * w;                 // stored as a square root for precision
    det += d * w;
    bump += (T * (d.x * 2.0 - 1.0) + B * (d.y * 2.0 - 1.0)) * w;
}
// Distance to the border between the cells around scattered points: straight, branching lines.
float crackLine(vec2 p) {
    vec2 i = floor(p), f = p - i;
    float a = 9.0, b = 9.0;
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) {
        vec2 c = vec2(x, y), h = vec2(hash21(i + c), hash21(i + c + 57.3)), r = c + h - f;
        float d = dot(r, r);
        if (d < a) { b = a; a = d; } else if (d < b) b = d;
    }
    return sqrt(b) - sqrt(a);
}
// Signs: 5 x 5 letters (ACDEFHILMNOPRSTU), and words made of them, six letters to a number.
const int kLetters[17] = int[17](0, 18415150, 31491134, 16303663, 32554047, 1096767, 18415153, 14815374, 32539681, 18405233, 18667121, 15255086, 1097263, 18136623, 16267326, 4329631, 15255089);
const int kWords[20] = int[20](0, 0, 511064422, 257, 280336462, 0, 136552812, 0, 144613, 0, 376931822, 10, 270377, 0, 43133154, 0, 8535398, 0, 544310766, 9);
const int kLength[10] = int[10](0, 8, 6, 6, 4, 7, 4, 6, 5, 7);
float lettering(vec2 q, vec2 size, int word) {
    float n = float(kLength[word]), unit = min(size.x / (n * 6.0 + 1.0), size.y / 7.0);
    vec2 p = q / unit + vec2(n * 6.0 - 1.0, 5.0) * 0.5;
    if (p.x < 0.0 || p.y < 0.0 || p.y >= 5.0 || p.x >= n * 6.0) return 0.0;
    int c = int(p.x / 6.0), x = int(mod(p.x, 6.0)), y = 4 - int(p.y);
    if (x > 4) return 0.0;
    int letter = (kWords[word * 2 + c / 6] >> (5 * (c % 6))) & 31;
    return float((kLetters[letter] >> (y * 5 + x)) & 1);
}
// Layers of red rock, each with its own colour, bent a little.
vec3 redRock(vec3 p) {
    float y = p.y * 0.62 + 3.0 * texture(noiseTex, p.xz * 0.004).r + 0.35 * texture(noiseTex, p.xz * 0.05).r, k = floor(y), t = hash21(vec2(k, 3.7));
    vec3 band = mix(vec3(0.42, 0.14, 0.065), vec3(0.66, 0.33, 0.17), t);
    band = mix(band, vec3(0.72, 0.52, 0.36), step(0.84, t));
    return band * (1.0 - 0.30 * smoothstep(0.88, 1.0, fract(y)));
}
// Something that covers a share `w` of the ground: in patches, whose edges follow the noise.
float cover(float w, float noise) { return smoothstep(noise - 0.13, noise + 0.13, w * 1.28 - 0.14); }
void main() {
    bool glass = Pi.y == 1;
    vec3 N = normalize(vNormal), V = normalize(F.cam.xyz - vWorld);
    if (glass && dot(N, V) < 0.0) N = -N;
    vec3 geoN = N;

    // Project the texture from three sides, in metres, so nothing ever stretches.
    vec3 w = pow(abs(normalize(vLocalN)), vec3(8.0)); w /= w.x + w.y + w.z;
#ifdef LOW
    w = w.x > max(w.y, w.z) ? vec3(1, 0, 0) : w.y > w.z ? vec3(0, 1, 0) : vec3(0, 0, 1);
#endif
    vec3 lp = vLocal * 0.5;                    // one texture tile covers 2 m
    vec3 dx = dFdx(lp), dy = dFdy(lp);
    float off = vMisc.y;
    vec2 shift = vec2(off, 0.0625 + floor(off * 16.0) * 0.125); // centres boards on planks, varies per object
    vec4 alb = vec4(0), det = vec4(0); vec3 bump = vec3(0);
    bool snowy = abs(vSize.w - 20.0) < 0.5, strata = abs(vSize.w - 21.0) < 0.5, wild = vSize.w > 22.5, water = vSize.w > 18.5 && !snowy && !strata && !wild;
    float layer = snowy || wild ? 9.0 : strata ? 5.0 : vSize.w > 15.0 ? 12.0 : vSize.w;                // rows of windows and signs are painted steel underneath
    addAxis(w.x, lp.zy + shift, dx.zy, dy.zy, vec3(0, 0, 1), vec3(0, 1, 0), layer, alb, det, bump);
    addAxis(w.y, lp.zx + shift, dx.zx, dy.zx, vec3(0, 0, 1), vec3(1, 0, 0), layer, alb, det, bump);
    addAxis(w.z, lp.xy + shift, dx.xy, dy.xy, vec3(1, 0, 0), vec3(0, 1, 0), layer, alb, det, bump);
    N = normalize(N + rotate(vRot, bump) * (glass ? 0.0 : 1.0));

    float bare = layer == 10.0 || (layer == 12.0 && vSize.w < 15.0) ? 1.0 - smoothstep(0.02, 0.10, alb.a) : 0.0; // chipped paint shows rust
    vec3 albedo = mix(alb.rgb * vTint.rgb, alb.rgb, bare);
    float metal = vTint.w;
    float rough = clamp(det.z * vMisc.x, 0.045, 1.0);

    // Towers: rows of windows drawn on the outer wall. Signs: a word on both large sides.
    vec3 lamp = albedo;
    if (snowy) {
        float grain = hash21(floor(vWorld.xz * 40.0) + floor(vWorld.y * 40.0));
        albedo = lamp = vTint.rgb * vec3(0.80, 0.84, 0.90) * (0.90 + 0.10 * alb.a);
        rough = 0.75 + 0.2 * alb.a - 0.45 * step(0.996, grain) * step(distance(vWorld, F.cam.xyz), 14.0);       // it glitters
        N = normalize(mix(N, geoN, 0.55));
        metal = 0.0;
    } else if (strata) {
        albedo = lamp = mix(redRock(vWorld), vec3(0.60, 0.30, 0.16), 0.55 * smoothstep(0.90, 0.99, geoN.y)) * vTint.rgb * (0.70 + 0.45 * alb.a);
        rough = 0.92;
        metal = 0.0;
    }
    // Open ground, and what the regions lay over the roads and yards near their edges.
    vec4 land = glass ? vec4(0.0) : texture(landTex, (vWorld.xz + vec2(520.0, 640.0)) / vec2(1536.0, 1024.0));
    if (wild) land.rgb = max(land.rgb, vTint.rgb);
    if (wild || ((layer == 8.0 || layer == 0.0) && geoN.y > 0.9 && vWorld.y < 0.135 && vWorld.y > -0.2 && land.r + land.b > 0.02)) {
        float patchy = clamp((texture(noiseTex, vWorld.xz * 0.017).r * 0.45 + texture(noiseTex, vWorld.xz * 0.09).r * 0.33 + texture(noiseTex, vWorld.zx * 0.47).r * 0.22 - 0.5) * 2.4 + 0.5, 0.0, 1.0);
        vec3 soil = wild ? alb.rgb : pow(textureGrad(albedoTex, vec3(lp.zx, 9.0), dx.zx, dy.zx).rgb, vec3(2.0));
        vec3 green = soil * mix(vec3(0.42, 0.61, 0.20), vec3(0.80, 0.72, 0.30), smoothstep(0.02, 0.45, land.r));     // grass dries up towards the desert
        float gr, pa, sa;
        if (wild) {
            albedo = soil * vec3(0.80, 0.64, 0.47);
            gr = cover(land.b, patchy); pa = smoothstep(0.25, 0.75, land.a + 0.35 * (patchy - 0.5)); sa = cover(land.r, 1.0 - patchy);
        } else { gr = cover(land.b * (layer == 8.0 ? 1.0 : 0.72), patchy); pa = 0.0; sa = cover(land.r * (layer == 8.0 ? 0.40 : 0.55), 1.0 - patchy); if (layer == 8.0) { gr *= 1.0 - smoothstep(0.0, 0.15, land.g); green = soil * vec3(0.95, 0.78, 0.55); } }
        albedo = mix(albedo, green, gr);
        albedo = mix(albedo, soil * vec3(0.95, 0.78, 0.55), pa);
        albedo = mix(albedo, soil * vec3(1.25, 0.88, 0.56), sa * (1.0 - 0.6 * pa));
        // Rock comes through where it is steep.
        float steep = wild ? smoothstep(0.86, 0.76, geoN.y + 0.16 * (patchy - 0.5)) * smoothstep(0.985, 0.95, geoN.y) : 0.0;
        if (steep > 0.0) albedo = mix(albedo, mix(vec3(0.24, 0.23, 0.21), redRock(vWorld), smoothstep(0.1, 0.5, land.r) * step(vWorld.z, 60.0)) * (0.55 + 0.8 * alb.a), steep);
        land.g *= 1.0 - 0.8 * steep;
        float loose = max(gr, sa);
        rough = mix(rough, 0.93, loose);
        metal = 0.0;
        lamp = albedo;
    }
    if (vSize.w > 15.0 && !water && !snowy && !strata && !wild) {
        bool alongX = vSize.x > vSize.z;
        vec2 q = alongX ? vLocal.xy : vLocal.zy, size = alongX ? vSize.xy : vSize.zy, aa = max(alongX ? abs(dx.xy) + abs(dy.xy) : abs(dx.zy) + abs(dy.zy), vec2(0.001)) * 1.5;
        float side = alongX ? vLocalN.z : -vLocalN.x;
        if (abs(side) < 0.7) lamp = vec3(0.0);
        else if (vSize.w > 17.5) {
            float ink = lettering(vec2(q.x * sign(side), q.y), size, clamp(int(vMisc.x + 0.5), 0, 9));
            albedo = lamp = mix(vTint.rgb, vec3(0.88, 0.87, 0.82), ink);
            rough = 0.45;
        } else {
            bool curtain = vSize.w < 16.5;
            vec2 cell = size / max(vec2(1.0), floor(size / vec2(curtain ? 1.4 : 2.1, 3.1) + 0.5)), u = q + size * 0.5, id = floor(u / cell), t = u - id * cell;
            vec4 pane = curtain ? vec4(0.05, 0.80, cell.x - 0.05, cell.y - 0.05) : vec4(0.42, 0.95, cell.x - 0.42, cell.y - 0.45);
            vec2 lo = smoothstep(pane.xy - aa, pane.xy + aa, t), hi = vec2(1.0) - smoothstep(pane.zw - aa, pane.zw + aa, t);
            float win = lo.x * lo.y * hi.x * hi.y, h = hash21(id + off * 131.0 + size);
            vec3 pale = mix(vec3(0.05, 0.065, 0.08), vec3(0.24, 0.22, 0.19), step(0.86, h));      // a blind is down here and there
            if (curtain) albedo *= 0.55;
            albedo = mix(albedo, curtain ? vTint.rgb * (0.85 + 0.3 * h) : pale, win);
            metal = mix(metal, curtain ? 0.75 : 0.0, win);
            rough = mix(rough, 0.09, win);
            N = normalize(mix(N, geoN, win));
            lamp = vec3(1.0, 0.74, 0.42) * win * step(0.55, fract(h * 7.3));
        }
    }

    float cracked = 0.0;
    if (water) {
        // Waves: the slope of three layers of noise that slide over each other. They flatten far away, where they would only flicker.
        float t = F.opts.z, near = 1.0 / (1.0 + distance(vWorld, F.cam.xyz) * 0.02), wind = 0.6 + 0.10 * length(F.wind.xz);
        vec2 p = vWorld.xz, e = vec2(0.012, 0.0), s = vec2(0.0);
        for (int i = 0; i < 3; ++i) {
            float k = i == 0 ? 0.021 : i == 1 ? 0.053 : 0.17;
            vec2 q = p * k + t * k * (i == 0 ? vec2(0.9, 0.5) : i == 1 ? vec2(-0.6, 0.9) : vec2(0.5, -0.8));
            float h = texture(noiseTex, q).r;
            s += vec2(texture(noiseTex, q + e.xy).r - h, texture(noiseTex, q + e.yx).r - h) * (i == 2 ? 0.9 + 2.0 * F.weather.y : 0.8);
        }
        N = normalize(geoN + vec3(s.x, 0.0, s.y) * near * wind * (1.0 + 2.0 * vFoam) * step(0.5, geoN.y));
        rough = 0.08 + 0.5 * vFoam;
        albedo = vec3(0.0);
        metal = 0.0;
    }
    // Large, soft variation in world space hides repetition; grime gathers low down.
    float broad = texture(noiseTex, vWorld.xz * 0.0145 + vWorld.y * 0.02).r;
    if (!glass) albedo *= 0.80 + 0.40 * broad;
    if (layer == 0.0) albedo *= 1.0 - 0.22 * smoothstep(0.55, 0.0, vWorld.y) * smoothstep(0.25, 0.75, texture(noiseTex, vWorld.xz * 0.12 + vWorld.y * 0.06).r);

    // Damage shows as cracks that widen and branch.
    if (vMisc.w > 0.02) {
        vec2 q = w.x > 0.5 ? vLocal.zy : w.y > 0.5 ? vLocal.zx : vLocal.xy;
        q += off * 3.0;
        float line = min(crackLine(q * 2.6 + 0.35 * (texture(noiseTex, q * 0.3).r - 0.5)), crackLine(q * 7.0 + 9.0) * 0.5 + 0.10 * (1.0 - vMisc.w));
        float wide = 0.012 + 0.05 * vMisc.w * texture(noiseTex, q * 0.13 + 0.7).r;
        float crack = smoothstep(wide, wide * 0.25, line);
        if (glass) { albedo = mix(albedo, vec3(1.0), crack); cracked = crack; }
        else { albedo *= 1.0 - 0.82 * crack; metal *= 1.0 - crack; rough = mix(rough, 1.0, crack); }
    }
    float ao = det.w;
    // Rain and snow lie only where the sky can be seen from: a depth map from straight above tells.
    float white = max(F.air.z * (1.0 - 0.9 * land.r), land.g * (layer == 8.0 ? 0.52 : 1.1)), damp = F.air.y * (1.0 - 0.85 * land.r) * (1.0 - land.g);
    if (damp + white > 0.004 && !glass && !snowy) {
        vec4 q = F.shadow[3] * vec4(vWorld + geoN * 0.18 + vec3(0.0, 0.10, 0.0), 1.0);
        float open = any(greaterThan(abs(q.xy), vec2(0.98))) ? 1.0 : texture(shadowMap, vec4(q.xy * 0.5 + 0.5, 3.0, q.z * 0.5 + 0.5));
        float flatUp = smoothstep(0.85, 0.98, geoN.y), wet = damp * open * (0.55 + 0.45 * flatUp);
        albedo *= 1.0 - 0.45 * wet * (1.0 - metal);
        rough = mix(rough, min(rough, 0.32), wet);
        // Water stands in the low spots.
        float pool = smoothstep(0.50, 0.60, texture(noiseTex, vWorld.xz * 0.037).r * 0.7 + broad * 0.3 + 0.10 * (damp - 1.0)) * flatUp * wet * step(vWorld.y, 0.6);
        if (pool > 0.0) {
            vec2 r = vec2(texture(noiseTex, vWorld.xz * 0.9 + vec2(F.opts.z * 0.9, 0.0)).r - texture(noiseTex, vWorld.xz * 0.9 - vec2(F.opts.z * 1.1, 0.3)).r,
                          texture(noiseTex, vWorld.zx * 0.8 + vec2(0.0, F.opts.z)).r - texture(noiseTex, vWorld.zx * 0.8 - vec2(0.4, F.opts.z)).r);
            N = normalize(mix(N, geoN + vec3(r.x, 0.0, r.y) * (0.015 + 0.10 * F.weather.y), pool));
            rough = mix(rough, 0.06, pool);
            albedo *= 1.0 - 0.45 * pool;
        }
        float lies = min(1.0, white) * open * smoothstep(0.35, 0.75, N.y);
        lies *= smoothstep(1.0 - white, 1.35 - white, texture(noiseTex, vWorld.xz * 0.21 + vWorld.y * 0.1).r * 0.6 + 0.4 * alb.a + 0.25);
        albedo = mix(albedo, vec3(0.80, 0.83, 0.88), lies);
        rough = mix(rough, 0.92, lies);
        metal *= 1.0 - lies;
        ao = mix(ao, 1.0, lies);
        N = normalize(mix(N, geoN, lies * 0.6));
    }
    if (F.opts.x > 0.5 && !glass) ao *= texture(aoTex, gl_FragCoord.xy * F.screen.zw).r;

    vec3 L = F.sun.xyz, H = normalize(L + V);
    // Rounding can push these just past 1, and pow() of a negative number is not a number.
    float NoL = clamp(dot(N, L), 0.0, 1.0), NoV = clamp(dot(N, V), 1e-3, 1.0), NoH = clamp(dot(N, H), 0.0, 1.0), VoH = clamp(dot(V, H), 0.0, 1.0);
    vec3 f0 = mix(vec3(0.04), albedo, metal), diffuse = albedo * (1.0 - metal);
    float a = rough * rough, a2 = a * a;
    float D = a2 / (PI * pow(NoH * NoH * (a2 - 1.0) + 1.0, 2.0));
    float Vis = 0.5 / mix(2.0 * NoL * NoV, NoL + NoV, a);
    vec3 Fr = f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0);
    float geo = max(dot(geoN, L), 0.0);
    float shadow = geo > 0.0 || glass ? sunShadow(vWorld, geoN, geo) : 0.0;
    vec3 sunSpec = min(D * Vis, 60.0) * Fr;
    vec3 c = (diffuse / PI * (1.0 - Fr) + sunSpec) * F.sunColor.rgb * NoL * shadow;

    // Light from the sky, plus a little bounced off sunlit ground.
    vec3 bounce = vec3(0.17, 0.155, 0.13) * F.sunColor.rgb * max(L.y, 0.0) / PI * max(0.0, 0.5 - 0.5 * N.y) * 0.55;
    float room = max(0.0, -vMisc.z);        // below zero: lamps in a room light it, and little of the sky gets in
    c += diffuse * (skyLight(N) / PI + bounce) * ao * (room > 0.0 ? 0.35 : 1.0);
    c += diffuse * vec3(1.0, 0.90, 0.76) * room * (0.72 + 0.28 * N.y) * ao;
    c += diffuse * vec3(0.7, 0.8, 1.0) * F.weather.x * (0.55 + 0.45 * N.y) * ao;
    vec3 R = reflect(-V, N);
    vec2 env = clamp(1.0 - rough * vec2(1.0, 0.62), 0.0, 1.0);
    vec3 Fe = f0 + (max(vec3(1.0 - rough), f0) - f0) * pow(1.0 - NoV, 5.0);
    float specAO = clamp(pow(NoV + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0);
    vec3 refl = textureLod(skyTex, skyUV(R), sqrt(rough) * 6.5).rgb;
    if (R.y < 0.1) refl = mix(refl, (skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI) * vec3(0.17, 0.155, 0.13), smoothstep(0.1, -0.25, R.y));
    c += refl * Fe * mix(1.0, env.x, 0.35) * specAO;
    c += lamp * max(0.0, vMisc.z);

    // Haze thickens with distance and thins with height.
    vec3 ray = vWorld - F.cam.xyz;
    float dist = length(ray);
    float fog = 1.0 - exp(-dist * haziness() * exp(-max(0.0, 0.5 * (vWorld.y + F.cam.y)) * 0.03));
    vec3 fd = normalize(vec3(ray.x, abs(ray.y) * 0.3 + dist * 0.04, ray.z));
    vec3 fogColor = textureLod(skyTex, skyUV(fd), 2.5).rgb * airTint();
    if (F.air.x > 0.0) {
        fogColor += vec3(0.35, 0.4, 0.5) * F.weather.x;
        fog = 1.0 - (1.0 - fog) * (1.0 - fogOver(ray));
    }
    float alpha = 1.0;
    if (glass) {
        float fres = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
        // Thick edges look green, as real glass does.
        vec3 inside = vSize.xyz * 0.5 - abs(vLocal);
        float lo = min(inside.x, min(inside.y, inside.z)), hi = max(inside.x, max(inside.y, inside.z)), second = inside.x + inside.y + inside.z - lo - hi;
        float edge = vRound > 0.0 ? smoothstep(0.016, 0.004, second) : 0.0;
        vec3 body = (skyLight(N) / PI + F.sunColor.rgb * NoL * shadow * 0.06) * mix(vec3(0.16, 0.24, 0.21), vec3(0.20, 0.55, 0.42), edge);
        alpha = water ? mix(0.86, 1.0, fres) : clamp(mix(0.13, 0.62, edge) + fres, 0.0, 1.0);
        if (water) { body = vTint.rgb * (skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI * 1.4) * 4.0; edge = 1.0;
            if (vFoam > 0.0) {                                       // fast water is brown with sand, and white where it breaks
                vec3 day = skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI * shadow;
                vec2 q = vWorld.xz * vec2(0.30, 0.085) - F.opts.z * vec2(0.0, 0.55);                    // streaks, down the canyon
                float churn = 0.55 * texture(noiseTex, q).r + 0.45 * texture(noiseTex, q * 3.1 + vec2(0.3, 0.1)).r;
                float white = 0.75 * smoothstep(0.30, 1.0, vFoam) * smoothstep(0.44, 0.74, churn + 0.10 * vFoam);
                body = mix(mix(body, vec3(0.30, 0.19, 0.11) * day, smoothstep(0.0, 0.25, vFoam)), vec3(0.62, 0.55, 0.47) * day, white);
            }
        }
        c = refl * fres + sunSpec * F.sunColor.rgb * NoL * shadow + body * (alpha - fres * 0.5) + albedo * vMisc.z * 0.3;
        c += cracked * skyLight(vec3(0, 1, 0)) / PI * 0.8;
        alpha = min(1.0, alpha + cracked * 0.7);
    }
    c = mix(c, fogColor * alpha, fog);
    if (any(isnan(c))) c = vec3(0.0);       // one bad pixel would spread through the glow
    oColor = vec4(c, alpha);
}
