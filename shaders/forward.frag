in vec3 vWorld;
in vec3 vNormal;
in vec3 vLocal;
in vec3 vLocalN;
flat in vec4 vRot, vSize, vTint, vMisc;
flat in float vRound;
in float vFoam;
out vec4 oColor;

//LIGHT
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
const int kWords[34] = int[34](0, 0, 511064422, 257, 280336462, 0, 136552812, 0, 144613, 0, 376931822, 10, 270377, 0, 43133154, 0, 8535398, 0, 544310766, 9, 448148705, 15, 516993155, 463280, 318913033, 0, 149983439, 13, 379828258, 0, 273772, 0, 109925, 0);
const int kLength[17] = int[17](0, 8, 6, 6, 4, 7, 4, 6, 5, 7, 7, 10, 6, 7, 6, 4, 4);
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
// The pattern of a texture repeats every 2 m. A second look at it, turned and larger, breaks that up, and from far away it fades into its mean colour.
vec3 broken(vec2 uv, vec2 dx, vec2 dy, float layer, float far) {
    const mat2 turn = mat2(0.8, 0.6, -0.6, 0.8);
    vec3 a = textureGrad(albedoTex, vec3(uv, layer), dx, dy).rgb, b = textureGrad(albedoTex, vec3(turn * uv * 0.23 + 0.37, layer), turn * dx * 0.23, turn * dy * 0.23).rgb, m = textureLod(albedoTex, vec3(uv, layer), 9.0).rgb;
    a *= a; b *= b; m *= m;
    return mix(a, m, far * 0.75) * mix(vec3(1.0), b / max(m, vec3(0.004)), 0.5);
}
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
    bool snowy = abs(vSize.w - 20.0) < 0.5, strata = abs(vSize.w - 21.0) < 0.5, wild = abs(vSize.w - 23.0) < 0.5, plant = vSize.w > 23.5, water = vSize.w > 18.5 && !snowy && !strata && !wild && !plant;
    float layer = plant ? (vSize.w < 24.5 ? 18.0 : vSize.w < 25.5 ? 19.0 : vSize.w < 26.5 ? 17.0 : 20.0) : snowy || wild ? 9.0 : strata ? 5.0 : vSize.w > 15.0 ? 12.0 : vSize.w;                // rows of windows and signs are painted steel underneath
    addAxis(w.x, lp.zy + shift, dx.zy, dy.zy, vec3(0, 0, 1), vec3(0, 1, 0), layer, alb, det, bump);
    addAxis(w.y, lp.zx + shift, dx.zx, dy.zx, vec3(0, 0, 1), vec3(1, 0, 0), layer, alb, det, bump);
    addAxis(w.z, lp.xy + shift, dx.xy, dy.xy, vec3(1, 0, 0), vec3(0, 1, 0), layer, alb, det, bump);
    float dist = distance(vWorld, F.cam.xyz), away = smoothstep(10.0, 70.0, dist);
    if (!wild && (layer == 0.0 || layer == 5.0 || layer == 8.0 || layer == 9.0 || layer == 17.0)) {
        vec2 uv = w.x > 0.5 ? lp.zy : w.y > 0.5 ? lp.zx : lp.xy;
        alb.rgb = broken(uv + shift, w.x > 0.5 ? dx.zy : w.y > 0.5 ? dx.zx : dx.xy, w.x > 0.5 ? dy.zy : w.y > 0.5 ? dy.zx : dy.xy, layer, away);
    }
    if (plant && layer > 17.5) alb.rgb = mix(vec3(0.10, 0.13, 0.06), alb.rgb * 1.8, alb.a);        // hedges and cut wood of trees: dark between the leaves
    N = normalize(N + rotate(vRot, bump) * (glass ? 0.0 : 1.0 - 0.6 * away));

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
        // Weather has worn the layers into ledges and washed gullies down the walls.
        vec2 along = vec2(dot(vWorld.xz, normalize(vec2(-geoN.z, geoN.x) + 1e-4)), vWorld.y);
        float gully = texture(noiseTex, along * vec2(0.055, 0.008)).r, ledge = texture(noiseTex, along * vec2(0.012, 0.23) + 0.4).r, crumb = texture(noiseTex, along * 0.31).r, wall = smoothstep(0.95, 0.75, geoN.y);
        albedo *= mix(1.0, (0.62 + 0.76 * gully) * (0.70 + 0.60 * ledge) * (0.80 + 0.40 * crumb), wall);
        lamp = albedo;
        N = normalize(N + (vec3(0.0, 1.2, 0.0) * (ledge - 0.5) + vec3(-geoN.z, 0.0, geoN.x) * (texture(noiseTex, along * vec2(0.055, 0.008) + vec2(0.01, 0.0)).r - gully) * 5.0) * wall);
    }
    // Open ground, and what the regions lay over the roads and yards near their edges.
    vec4 land = glass ? vec4(0.0) : texture(landTex, (vWorld.xz + vec2(520.0, 640.0)) / vec2(1536.0, 1024.0));
    float matt = 0.0;                                 // grass and sand soak water up
    bool woods = wild && vTint.b > 1.5;               // the hills beyond the map
    if (wild) land.rgb = max(land.rgb, min(vTint.rgb, vec3(1.0)));
    if (wild || ((layer == 8.0 || layer == 0.0) && geoN.y > 0.9 && vWorld.y < 0.135 && vWorld.y > -0.2 && land.r + land.b > 0.02)) {
        float patchy = patchiness(vWorld.xz);
        vec2 gu = vWorld.xz * 0.5, gx = dFdx(gu), gy = dFdy(gu);
        float gr, pa, sa;
        if (wild) { gr = cover(land.b, patchy); pa = smoothstep(0.25, 0.75, land.a + 0.35 * (patchy - 0.5)); sa = cover(land.r, 1.0 - patchy); }
        else { gr = cover(land.b * (layer == 8.0 ? 1.0 : 0.72), patchy); pa = 0.0; sa = cover(land.r * (layer == 8.0 ? 0.40 : 0.55), 1.0 - patchy); if (layer == 8.0) gr *= 1.0 - smoothstep(0.0, 0.15, land.g); }
        float shows = max(pa, 1.0 - max(gr, sa));
        vec3 soil = shows < 0.02 || layer == 0.0 ? alb.rgb : broken(gu, gx, gy, 9.0, away);
        vec3 earth = soil * vec3(0.80, 0.70, 0.56);
        if (wild) albedo = earth;
        vec4 laid = vec4(0.5, 0.5, 0.9, 1.0);                                // the relief of what lies on top
        if (gr > 0.01) {
            vec3 green = broken(gu * 1.9, gx * 1.9, gy * 1.9, 15.0, away) * mix(vec3(0.86, 0.96, 0.80), vec3(1.9, 1.35, 1.7), smoothstep(0.02, 0.45, land.r));     // grass dries up towards the desert
            green *= mix(vec3(0.80, 0.84, 0.80), vec3(1.28, 1.14, 0.95), texture(noiseTex, vWorld.xz * 0.006).r) * (0.75 + 0.5 * texture(noiseTex, vWorld.zx * 0.031).r);
            if (layer == 8.0) green = earth;
            albedo = mix(albedo, green, gr);
            laid = mix(laid, textureGrad(detailTex, vec3(gu * 1.9, 15.0), gx * 1.9, gy * 1.9), gr);
        }
        albedo = mix(albedo, soil * vec3(0.98, 0.84, 0.66), pa);
        if (sa > 0.01) {
            sa *= 1.0 - 0.45 * pa;
            albedo = mix(albedo, broken(gu, gx, gy, 16.0, away) * vec3(1.02, 0.93, 0.84), sa);
            laid = mix(laid, textureGrad(detailTex, vec3(gu, 16.0), gx, gy), sa);
        }
        // Rock comes through where it is steep.
        float steep = wild ? smoothstep(0.86, 0.76, geoN.y + 0.16 * (patchy - 0.5)) * smoothstep(0.985, 0.95, geoN.y) : 0.0;
        if (woods) {
            float crowns = texture(noiseTex, (vWorld.xz + vec2(1.1, -0.9) * vWorld.y) * 0.055).r, where = smoothstep(0.40, 0.50, texture(noiseTex, (vWorld.xz + vec2(0.8, 0.6) * vWorld.y) * 0.0043).r + 0.25 * (crowns - 0.5));
            albedo = mix(albedo, vec3(0.034, 0.058, 0.022) * (0.35 + 1.5 * crowns), where);
            steep = 0.0;
        }
        if (steep > 0.0) albedo = mix(albedo, mix(vec3(0.24, 0.23, 0.21), redRock(vWorld), smoothstep(0.1, 0.5, land.r) * step(vWorld.z, 60.0)) * (0.55 + 0.8 * alb.a), steep);
        land.g *= 1.0 - 0.8 * steep;
        float loose = max(gr, sa) * (1.0 - steep);
        N = normalize(mix(N, normalize(geoN + vec3(laid.x * 2.0 - 1.0, 0.0, laid.y * 2.0 - 1.0) * (1.0 - 0.6 * away)), loose));
        rough = mix(rough, 0.95, loose);
        matt = loose;
        det.w = mix(det.w, laid.w, loose);
        metal = 0.0;
        lamp = albedo;
    }
    if (vSize.w > 15.0 && !water && !snowy && !strata && !wild && !plant) {
        bool alongX = vSize.x > vSize.z;
        vec2 q = alongX ? vLocal.xy : vLocal.zy, size = alongX ? vSize.xy : vSize.zy, aa = max(alongX ? abs(dx.xy) + abs(dy.xy) : abs(dx.zy) + abs(dy.zy), vec2(0.001)) * 1.5;
        float side = alongX ? vLocalN.z : -vLocalN.x;
        if (abs(side) < 0.7) lamp = vec3(0.0);
        else if (vSize.w > 17.5) {
            float ink = lettering(vec2(q.x * sign(side), q.y), size, clamp(int(vMisc.x + 0.5), 0, 16));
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
    if (damp + white > 0.004 && !glass && !snowy && !woods) {
        vec4 q = F.shadow[3] * vec4(vWorld + geoN * 0.18 + vec3(0.0, 0.10, 0.0), 1.0);
        float open = any(greaterThan(abs(q.xy), vec2(0.98))) ? 1.0 : texture(shadowMap, vec4(q.xy * 0.5 + 0.5, 3.0, q.z * 0.5 + 0.5));
        float flatUp = smoothstep(0.85, 0.98, geoN.y), wet = damp * open * (0.55 + 0.45 * flatUp);
        albedo *= 1.0 - 0.45 * wet * (1.0 - metal);
        rough = mix(rough, min(rough, 0.32), wet * (1.0 - 0.85 * matt));
        // Water stands in the low spots.
        float pool = smoothstep(0.50, 0.60, texture(noiseTex, vWorld.xz * 0.037).r * 0.7 + broad * 0.3 + 0.10 * (damp - 1.0)) * flatUp * wet * step(vWorld.y, 0.6) * (1.0 - matt);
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

    vec4 air = haze(vWorld);
    float alpha = 1.0;
    if (glass) {
        float fres = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
        // Thick edges look green, as real glass does.
        vec3 inside = vSize.xyz * 0.5 - abs(vLocal);
        float lo = min(inside.x, min(inside.y, inside.z)), hi = max(inside.x, max(inside.y, inside.z)), second = inside.x + inside.y + inside.z - lo - hi;
        float edge = vRound > 0.0 ? smoothstep(0.016, 0.004, second) : 0.0;
        vec3 body = (skyLight(N) / PI + F.sunColor.rgb * NoL * shadow * 0.06) * mix(vec3(0.16, 0.24, 0.21), vec3(0.20, 0.55, 0.42), edge);
        alpha = clamp(mix(0.13, 0.62, edge) + fres, 0.0, 1.0);
        if (water) {
            // The deeper, the bluer and darker; at the edge the ground shows, and foam washes over it.
            vec2 at = vWorld.xz + vec2(520.0, 640.0);
            bool known = all(greaterThan(at, vec2(1.0))) && all(lessThan(at, vec2(1535.0, 1023.0))) && vSize.w < 19.5;
            float depth = vSize.w > 19.5 ? 3.0 : known ? max(0.0, vWorld.y - texture(fieldTex, landUV(vWorld.xz)).x) : 9.0, thick = 1.0 - exp(-depth * 0.55);
            vec3 day = skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI;
            body = seaColor(thick) * day;
            edge = 1.0;
            alpha = mix(mix(0.22, 0.97, thick), 1.0, fres);
            if (known && vWorld.y < -1.0) {
                float wash = depth * 2.6 - 0.55 * sin(F.opts.z * 0.7 + 5.0 * texture(noiseTex, vWorld.xz * 0.02).r) + 1.6 * (texture(noiseTex, vWorld.xz * 0.23 + F.opts.z * 0.02).r - 0.5);
                float foam = smoothstep(1.1, 0.1, wash) * smoothstep(0.36, 0.60, texture(noiseTex, vWorld.xz * 0.9 - F.opts.z * 0.03).r + 0.12);
                body = mix(body, vec3(0.72, 0.76, 0.78) * day, foam);
                alpha = max(alpha, foam * 0.9);
            }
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
    c = mix(c, air.rgb * alpha, air.a);
    if (any(isnan(c))) c = vec3(0.0);       // one bad pixel would spread through the glow
    oColor = vec4(c, alpha);
}
