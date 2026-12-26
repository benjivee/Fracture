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
// What stands around in a town, for things that mirror: a row of buildings along the horizon, with the sky above it.
vec3 surroundings(vec3 R, vec3 sky, vec3 world, float rough) {
    float town = smoothstep(20.0, 80.0, world.x) * smoothstep(770.0, 720.0, world.x) * smoothstep(-150.0, -90.0, world.z) * smoothstep(190.0, 150.0, world.z);
    if (town < 0.01 || rough > 0.6) return sky;
    float az = atan(R.z, R.x) * 5.4 + (world.x + world.z) * 0.012, id = floor(az), f = fract(az), el = R.y / max(length(R.xz), 1e-3);
    float roof = 0.10 + 0.42 * hash21(vec2(id, 3.0)), soft = 0.02 + rough * 0.35;
    float wall = (1.0 - smoothstep(roof - soft, roof + soft, el)) * smoothstep(0.0, 0.03 + soft, f) * smoothstep(1.0, 0.97 - soft, f);
    float rows = 0.75 + 0.25 * step(0.45, fract(el * 26.0)) * step(0.3, fract(f * 5.0));
    vec3 n = normalize(vec3(-R.x, 0.0, -R.z)), lit = skyLight(n) / PI + F.sunColor.rgb * max(dot(n, F.sun.xyz), 0.0) / PI * 0.7;
    return mix(sky, lit * mix(vec3(0.13, 0.12, 0.11), vec3(0.34, 0.32, 0.29), hash21(vec2(id, 9.0))) * mix(rows, 0.85, min(1.0, rough * 4.0)), wall * town * 0.92);
}
// Roads as they are after some years of traffic: lanes worn smooth by wheels, patches, cracks filled with tar, oil, manholes, and dust and leaves along the edges.
void wornRoad(vec3 world, float dist, inout vec3 col, inout float rough, inout vec3 N, inout float cavity) {
    vec2 p = world.xz, size = vSize.xz;
    float near = 1.0 - smoothstep(25.0, 90.0, dist), wide = min(size.x, size.y), broad = texture(noiseTex, p * 0.021).r;
    col = mix(col, vec3(dot(col, vec3(0.33))) * vec3(1.02, 1.0, 0.965), 0.6) * 1.55 * (0.82 + 0.36 * broad);
    bool lane = max(size.x, size.y) > wide * 1.15 && wide > 5.0 && wide < 14.0;
    float across = size.x < size.y ? vLocal.x : vLocal.z, along = size.x < size.y ? p.y : p.x, half_ = wide * 0.5, edge = half_ - abs(across);
    if (lane) {
        float c = abs(abs(across) - wide * 0.25), track = exp(-(c - 0.78) * (c - 0.78) / 0.09), drip = exp(-c * c / 0.1024);         // not pow(): it knows no negative numbers
        float uneven = texture(noiseTex, vec2(along * 0.018, across * 0.10)).r;
        col *= 1.0 + 0.16 * track * (0.4 + uneven) - 0.24 * drip * smoothstep(0.35, 0.75, uneven);
        rough = mix(rough, rough * 0.80, track);
    }
    // Patches, laid square to the road.
    vec2 q = p / vec2(9.0, 7.0), id = floor(q), f = (fract(q) - 0.5) * vec2(9.0, 7.0);
    float has = step(0.70, hash21(id + 4.0));
    vec2 ps = vec2(0.6 + 2.4 * hash21(id + 11.0), 0.5 + 1.6 * hash21(id + 23.0)), d = abs(f - (vec2(hash21(id + 31.0), hash21(id + 37.0)) - 0.5) * 3.0) - ps;
    float inside = max(d.x, d.y) + 0.05 * (texture(noiseTex, p * 0.7).r - 0.5), aa = 0.01 + dist * 0.002, patchy = has * (1.0 - smoothstep(-aa, aa, inside));
    col = mix(col, col * mix(0.55, 0.80, hash21(id + 41.0)), patchy);
    col = mix(col, vec3(0.016), has * (1.0 - smoothstep(0.02, 0.035 + aa, abs(inside))) * 0.75);
    // Cracks, some of them sealed.
    if (near > 0.0) {
        float bend = texture(noiseTex, p * 0.11).r - 0.5, line = crackLine(p * 0.23 + bend * 0.9), where = smoothstep(0.42, 0.62, texture(noiseTex, p * 0.013 + 0.3).r);
        float tar = step(0.5, hash21(floor(p * 0.05))), crack = smoothstep(tar > 0.5 ? 0.020 : 0.007, 0.0, line) * where * near * (1.0 - patchy);
        col = mix(col, vec3(0.014), crack * 0.85);
        rough = mix(rough, tar > 0.5 ? 0.45 : 0.95, crack);
        float fine = smoothstep(0.035, 0.0, crackLine(p * 1.9 + bend * 1.5)) * smoothstep(0.60, 0.72, texture(noiseTex, p * 0.031 + 0.7).r) * near;
        col *= 1.0 - 0.55 * fine * (1.0 - patchy);
    }
    // Oil and spills.
    float oil = smoothstep(0.66, 0.80, texture(noiseTex, p * 0.19 + 0.2).r * 0.75 + 0.25 * broad);
    col *= 1.0 - 0.45 * oil;
    rough = mix(rough, 0.42, oil * 0.6);
    // Manholes.
    vec2 mi = floor(p / 31.0), mc = (mi + 0.5) * 31.0;
    if (lane && hash21(mi + 7.0) > 0.25) {
        mc = size.x < size.y ? vec2(world.x - across + wide * 0.23 * sign(hash21(mi) - 0.5), (mi.y + hash21(mi + 3.0)) * 31.0) : vec2((mi.x + hash21(mi + 3.0)) * 31.0, world.z - across + wide * 0.23 * sign(hash21(mi) - 0.5));
        vec2 e = p - mc; float r = length(e);
        if (r < 0.46) {
            float lid = 1.0 - smoothstep(0.325, 0.325 + aa, r), ring = smoothstep(0.33, 0.345, r) * (1.0 - smoothstep(0.40, 0.46, r)), tile = step(0.28, fract(e.x * 15.0)) * step(0.28, fract(e.y * 15.0 + 0.5 * floor(e.x * 15.0)));
            col = mix(col, vec3(0.085, 0.078, 0.070) * (0.55 + 0.6 * tile), lid); col = mix(col, vec3(0.03), ring * 0.8);
            rough = mix(rough, 0.45, lid);
        }
    }
    // Along the edge lie dust, grit and leaves.
    if (lane) {
        float grit = texture(noiseTex, p * 0.35).r, lies = smoothstep(1.15, 0.0, edge + 0.9 * (grit - 0.4)) * 0.75;
        col = mix(col, vec3(0.145, 0.125, 0.100) * (0.7 + 0.6 * texture(noiseTex, p * 2.1).r), lies);
        rough = mix(rough, 0.95, lies);
        if (near > 0.0 && dist < 40.0) {
            vec2 lq = p * 6.0, li = floor(lq), lf = fract(lq) - 0.5; float h = hash21(li), a = h * 40.0;
            lf = mat2(cos(a), sin(a), -sin(a), cos(a)) * (lf - (vec2(hash21(li + 2.0), hash21(li + 5.0)) - 0.5) * 0.5);
            float leaf = step(0.988 - 0.13 * smoothstep(0.9, 0.05, edge), h) * step(abs(lf.y), 0.13 * (1.0 - 9.0 * lf.x * lf.x));
            col = mix(col, mix(vec3(0.20, 0.10, 0.030), vec3(0.24, 0.19, 0.06), hash21(li + 9.0)), leaf * near);
        }
    }
}
// What rain and dust leave on walls: streaks from above, a splashed foot, and soot under ledges.
void wornWall(vec3 world, vec3 n, float dist, float much, inout vec3 col, inout float rough) {
    float u = abs(n.x) > 0.5 ? world.z : world.x, top = vSize.y * 0.5 - vLocal.y;
    float run = texture(noiseTex, vec2(u * 0.41 + vMisc.y, world.y * 0.017)).r * 0.65 + texture(noiseTex, vec2(u * 1.7, world.y * 0.05)).r * 0.35;
    float streak = smoothstep(0.48, 0.78, run) * (0.35 + 0.65 * smoothstep(3.0, 0.0, top)), foot = smoothstep(0.9, 0.0, world.y + 0.7 * (texture(noiseTex, vec2(u * 0.23, 0.4)).r - 0.5));
    float blot = smoothstep(0.55, 0.75, texture(noiseTex, vec2(u, world.y) * 0.052 + 0.2).r);
    col *= 1.0 - much * (0.42 * streak + 0.10 * blot);
    col = mix(col, vec3(0.115, 0.100, 0.082), much * 0.55 * foot);
    rough = min(1.0, rough + 0.1 * streak);
}
// The cab of a truck: a side window in its rubber, the door around it with a handle, and at the front of a flat one a grille between two pairs of lamps.
void cabSkin(bool flatNose, inout vec3 col, inout float rough, inout float metal) {
    float front = vSize.x * 0.5 - vLocal.x, down = vSize.y * 0.5 - vLocal.y;
    if (abs(vLocalN.z) > 0.5) {
        float back = min(1.30, vSize.x - 0.16), foot = min(vSize.y - 0.10, 1.52);
        vec2 mid = vec2((0.17 + back) * 0.5, 0.48), d = abs(vec2(front, down) - mid) - vec2((back - 0.17) * 0.5, 0.30) + 0.07;
        d.x += 0.10 * max(0.0, 0.5 - down) * step(front, mid.x) * 2.0;                       // the pillar at the front leans back
        float pane = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - 0.07;
        vec2 e = abs(vec2(front - (0.10 + back + 0.07) * 0.5, down - (0.12 + foot) * 0.5)) - vec2((back - 0.03) * 0.5, (foot - 0.12) * 0.5);
        float seam = abs(max(e.x, e.y)), grip = max(abs(front - back + 0.13) - 0.075, abs(down - 0.94) - 0.016);
        if (seam < 0.006) { col *= 0.12; rough = 0.8; }
        if (grip < 0.0) { col = vec3(0.03); rough = 0.4; }
        if (pane < 0.022) { col = vec3(0.012); rough = 0.6; }
        if (pane < 0.0) { col = vec3(0.014, 0.018, 0.020); rough = 0.05; }
    } else if (flatNose && vLocalN.x > 0.5) {
        float z = abs(vLocal.z), slat = step(0.35, fract(down * 17.0));
        if (z < 0.60 && abs(down - 1.28) < 0.17) { col = mix(vec3(0.012), vec3(0.10), slat); rough = 0.4; }
        if (abs(z - 0.86) < 0.19 && abs(down - 1.28) < 0.12) {
            float bowl = smoothstep(0.085, 0.075, length(vec2(abs(z - 0.86) - 0.09, down - 1.28)));
            col = mix(vec3(0.03), vec3(0.72), bowl); metal = 0.8 * bowl; rough = 0.07;
        }
    }
}

// The skin of a car: paint, seams between the doors, trim, grille, number plates, what is inside, and the dirt of the road. `c` is the place on the car
// in metres, front at +x, ground at 0. Everything is the same on both sides.
void carSkin(vec3 c, vec3 n, float dist, int livery, inout vec3 col, inout float rough, inout float metal, inout vec3 N) {
    vec2 ax = vec2(length(vec2(dFdx(c.x), dFdy(c.x))), length(vec2(dFdx(c.z), dFdy(c.z))));
    float ay = length(vec2(dFdx(c.y), dFdy(c.y))), h = abs(c.z), flank = smoothstep(0.45, 0.6, abs(n.z)), lid = smoothstep(0.6, 0.8, n.y), fine = 1.0 - smoothstep(12.0, 45.0, dist);
    #define SEAM(v, a) (smoothstep(0.004 + (a), 0.0015, abs(v)) * min(1.0, 0.006 / max(a, 0.0015)))
    #define IN(v, lo, hi, a) (smoothstep((lo) - (a), (lo) + (a), v) * (1.0 - smoothstep((hi) - (a), (hi) + (a), v)))
    if (livery == 2) col = mix(col, mix(vec3(0.02, 0.07, 0.26), vec3(0.62, 0.44, 0.02), step(0.5, fract(c.x * 1.6 + step(0.86, c.y) * 0.5)) * IN(c.y, 0.80, 0.92, 0.002)), flank * IN(c.y, 0.66, 0.92, ay) * IN(c.x, -2.0, 1.75, ax.x));
    if (livery == 3) col = mix(col, vec3(0.80, 0.79, 0.76), IN(h, 0.06, 0.26, ax.y) * lid);
    float seam = flank * IN(c.y, 0.31, 1.2, ay) * max(SEAM(c.x - 0.80 - 0.10 * smoothstep(0.8, 0.4, c.y), ax.x), max(SEAM(c.x + 0.36, ax.x), SEAM(c.x + 1.33 - 0.55 * smoothstep(0.86, 0.45, c.y), ax.x)));
    seam = max(seam, flank * IN(c.x, -0.80, 0.86, ax.x) * SEAM(c.y - 0.315, ay));
    float bonnet = step(0.90, c.x) * lid, boot = step(c.x, -1.60) * lid;
    seam = max(seam, bonnet * SEAM(h - 0.70 + 0.10 * smoothstep(1.2, 2.1, c.x), ax.y) * step(c.x, 2.02));
    seam = max(seam, boot * max(SEAM(h - 0.68, ax.y), SEAM(c.x + 1.63, ax.x) * step(h, 0.68)));
    seam = max(seam, (1.0 - flank) * (1.0 - lid) * SEAM(c.y - (c.x > 0.0 ? 0.555 : 0.62), ay) * 0.8);
    col *= 1.0 - 0.94 * seam * mix(0.6, 1.0, fine);
    rough = mix(rough, 0.8, seam);
    // Handles, a little ridge of their own.
    float grip = flank * max(IN(c.x, -0.29, -0.12, ax.x), IN(c.x, -1.17, -1.00, ax.x)) * IN(c.y, 0.875, 0.905, ay);
    col = mix(col, col * 0.55 + 0.02, grip);
    N = normalize(N + vec3(0.0, 0.7, 0.0) * grip * (c.y > 0.89 ? 1.0 : -1.0));
    // Black plastic: sills, the lower mouth, the grille, the foot of the windscreen.
    float black = 1.0 - smoothstep(0.285 - ay, 0.285 + ay, c.y), front = step(1.9, c.x), back = step(c.x, -1.9), end = (1.0 - flank) * (1.0 - lid);
    float mouth = front * IN(h, -1.0, 0.62 - 0.5 * abs(c.y - 0.37), ax.y) * IN(c.y, 0.30, 0.43, ay) * end, grille = front * IN(h, -1.0, 0.47, ax.y) * IN(c.y, 0.565, 0.70, ay) * end;
    black = max(black, back * end * IN(c.y, 0.0, 0.40, ay));
    black = max(black, max(mouth, grille));
    black = max(black, lid * IN(c.x, 0.88, 1.03, ax.x) * step(h, 0.72));
    black = max(black, step(0.80, h) * step(1.03, c.y) * step(0.5, c.x) * step(c.y, 1.09));
    col = mix(col, vec3(0.018), black);
    rough = mix(rough, 0.62, black);
    float bars = max(mouth, grille) * smoothstep(0.25, 0.45, abs(fract(c.y * 28.0) - 0.5)) * fine;
    col = mix(col, vec3(0.10), bars * 0.7);
    float chrome = grille * (1.0 - smoothstep(0.0, 0.010 + ay, abs(c.y - 0.695)));
    col = mix(col, vec3(0.75), chrome); metal = max(metal, chrome); rough = mix(rough, 0.18, chrome);
    // Number plates.
    float low = c.x > 0.0 ? 0.435 : 0.655, plate = end * (front + back) * IN(h, -1.0, 0.26, ax.y) * IN(c.y, low, low + 0.11, ay);
    if (plate > 0.0) {
        vec2 q = vec2((c.z * sign(c.x) + 0.23) / 0.46 * 7.0, (c.y - low - 0.02) / 0.07);
        float glyph = step(0.0, q.x) * step(q.x, 7.0) * step(0.0, q.y) * step(q.y, 1.0) * step(0.18, fract(q.x)) * step(fract(q.x), 0.82) * step(0.45, hash21(floor(vec2(fract(q.x) * 4.0, q.y * 5.0)) + floor(q.x) * 7.0 + floor(vMisc.y * 16.0) * 3.0));
        col = mix(col, mix(vec3(0.62, 0.62, 0.58), vec3(0.03, 0.04, 0.10), glyph * fine), plate);
        rough = mix(rough, 0.4, plate);
    }
    // Dust and splashes, most behind the wheels.
    float grit = texture(noiseTex, c.xy * vec2(0.9, 1.3) + vMisc.y).r, behind = max(smoothstep(0.65, 0.40, abs(c.x + 1.75)), smoothstep(0.55, 0.40, abs(c.x - 0.72)));
    float dirt = clamp(smoothstep(0.72, 0.24, c.y - 0.12 * behind) * (0.25 + 1.1 * grit * grit) * (0.45 + 0.55 * fract(vMisc.y * 5.0 + 0.3)) + 0.05 * grit, 0.0, 0.75);
    col = mix(col, vec3(0.155, 0.128, 0.098), dirt * (1.0 - 0.6 * plate));
    rough = mix(rough, 0.85, smoothstep(0.0, 0.5, dirt));
    // The wells of the wheels and the floor, and the seats and shelf behind the windows.
    vec2 w = vec2(1.32 - abs(c.x), 0.33 - c.y);
    float well = max(step(n.y, -0.6) * step(c.y, 0.75), step(length(w), 0.405) * step(h, 0.70));
    well = max(well, step(dot(w, vec2(sign(c.x), 1.0) * n.xy), -9.0));
    if (length(w) < 0.402 && dot(n.xy * vec2(sign(c.x), 1.0), w) > 0.12) well = 1.0;
    float inside = h < 0.775 && c.x > -1.60 && c.x < 0.95 && c.y > 0.985 && (n.y > 0.5 || c.y > 1.055 || h < 0.70) ? 1.0 : 0.0;
    float cloth = max(well, inside);
    if (cloth > 0.5) { col = well > 0.5 ? vec3(0.012) : vec3(0.030, 0.030, 0.033) * (n.y > 0.5 && c.y < 1.06 ? 0.5 : 1.0); rough = 0.9; metal = 0.0; }
}
// Desert camouflage: patches of sand, pale stone and brown, two metres and more across at `size` 1. The noise lies close to its middle, so the edges are narrow.
vec3 camouflage(vec3 p, float size) {
    vec2 q = (p.xz + vec2(0.6, 0.35) * p.y) / size;
    float a = 0.65 * texture(noiseTex, q * 0.070).r + 0.35 * texture(noiseTex, q * 0.23 + 0.31).r, b = 0.65 * texture(noiseTex, q * 0.085 + 0.47).r + 0.35 * texture(noiseTex, q * 0.26 + 0.13).r;
    vec3 c = vec3(0.41, 0.300, 0.175);
    c = mix(c, vec3(0.215, 0.135, 0.075), smoothstep(0.505, 0.525, a));
    return mix(c, vec3(0.53, 0.420, 0.280), smoothstep(0.545, 0.565, b));
}
void main() {
    if (cutAway(vMisc.w, vWorld.xz)) discard;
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
    bool snowy = abs(vSize.w - 20.0) < 0.5, strata = abs(vSize.w - 21.0) < 0.5, wild = abs(vSize.w - 23.0) < 0.5, plant = vSize.w > 23.5 && vSize.w < 27.5, car = vSize.w > 27.5, lava = abs(vSize.w - 22.0) < 0.5 && vTint.g > 0.5, water = vSize.w > 18.5 && !lava && !snowy && !strata && !wild && !plant && !car;
    float layer = car ? 6.0 : plant ? (vSize.w < 24.5 ? 18.0 : vSize.w < 25.5 ? 19.0 : vSize.w < 26.5 ? 17.0 : 20.0) : lava ? 5.0 : snowy || wild ? 9.0 : strata ? 5.0 : vSize.w > 15.0 ? 12.0 : vSize.w;                // rows of windows and signs are painted steel underneath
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
    vec3 lamp = albedo, seen = vec3(0.0);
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
    if (lava) {
        // A dark crust that drifts along, and between its plates and wherever it is thin the glow from below. Two copies take turns, so that it can flow for ever.
        float hot = vFoam, t = F.opts.z * 0.11, glow = 0.0, coarse = 0.0;
        vec2 way = geoN.xz / (0.08 + length(geoN.xz)) * 5.0 * hot;
        for (int i = 0; i < 2; ++i) {
            float ph = fract(t + 0.5 * float(i)), turn = floor(t + 0.5 * float(i));
            vec2 q = vWorld.xz - way * (ph - 0.5) + vec2(turn * 3.7, turn * 1.9 + 5.0 * float(i));
            float bend = texture(noiseTex, q * 0.021).r, n = texture(noiseTex, q * 0.045 + 0.06 * bend).r, m = texture(noiseTex, q * 0.16 + 0.1 * n).r;
            float seam = 1.0 - smoothstep(0.0, 0.10, abs(n - 0.5)), fine = 1.0 - smoothstep(0.0, 0.07, abs(m - 0.5));
            float w2 = 1.0 - abs(2.0 * ph - 1.0);
            glow += w2 * (0.75 * seam + 0.35 * fine + 0.45 * smoothstep(0.45, 0.75, bend));
            coarse += w2 * (0.6 * m + 0.4 * n);
        }
        float open = smoothstep(0.02, 0.35, hot);
        glow = clamp(glow * (0.30 + 0.62 * hot) + smoothstep(0.70, 1.0, hot) * 0.22 - 0.24, 0.0, 1.0) * open;
        vec2 rp = vWorld.xz * 0.12, e = vec2(0.006, 0.0);                                  // ropes and slabs of rock
        float r0 = texture(noiseTex, rp).r + 0.5 * texture(noiseTex, rp * 4.3).r;
        vec2 dents = vec2(texture(noiseTex, rp + e.xy).r + 0.5 * texture(noiseTex, rp * 4.3 + e.xy * 4.3).r, texture(noiseTex, rp + e.yx).r + 0.5 * texture(noiseTex, rp * 4.3 + e.yx * 4.3).r) - r0;
        albedo = lamp = mix(vec3(0.095, 0.087, 0.083) * (0.25 + 1.0 * smoothstep(0.45, 1.05, r0)) * (0.75 + 0.5 * alb.a), vec3(0.060, 0.054, 0.052) * (0.55 + 0.95 * coarse), open);
        seen = mix(vec3(0.75, 0.035, 0.003), vec3(4.6, 1.05, 0.10), smoothstep(0.20, 0.95, glow)) * smoothstep(0.02, 0.55, glow);
        rough = 0.86;
        metal = 0.0;
        N = normalize(mix(N, geoN, 0.25 + 0.5 * glow) - vec3(dents.x, 0.0, dents.y) * 4.0 * (1.0 - glow) / (1.0 + 0.02 * dist));
    }
    if (car && !glass) {
        int kind = int(vSize.w + 0.5);
        vec3 c = vLocal / vSize.xyz;                              // -0.5 to 0.5 in each direction
        N = geoN; metal = 0.0; rough = 0.10; albedo = vTint.rgb;
        if (kind == 39) {                                         // a camouflage net: strips of cloth knotted into it, with dark gaps between them
            vec2 q = (abs(vLocalN.y) > 0.5 ? vWorld.xz : vec2(vWorld.x + vWorld.z, vWorld.y)) * 2.6;
            float gap = texture(noiseTex, q * 0.31).r, fine = texture(noiseTex, q * 0.83 + 0.2).r, near = 1.0 - smoothstep(25.0, 90.0, dist);
            albedo = camouflage(vWorld, 1.6) * vTint.rgb * (0.70 + 0.60 * fine);
            albedo *= 1.0 - 0.80 * near * smoothstep(0.50, 0.40, gap);
            rough = 0.95;
            lamp = albedo;
        } else if (kind == 35) {                                         // sides with holes for the wheels: where they are, and how far each hole goes up
            vec4 at = vMisc.x < 1.5 ? vec4(3.20, -3.00, 99.0, 0.95) : vMisc.x < 2.5 ? vec4(-0.60, 99.0, 99.0, 1.21) : vMisc.x < 3.5 ? vec4(-0.40, 99.0, 99.0, 0.91) : vMisc.x < 4.5 ? vec4(-0.45, -1.65, 99.0, 1.50) : vec4(-0.20, 99.0, 99.0, 1.50);
            float r = vMisc.x < 1.5 ? 0.58 : vMisc.x < 3.5 ? 0.50 : 0.60, y = vLocal.y + vSize.y * 0.5, low = vMisc.x < 1.5 ? 0.04 : vMisc.x < 3.5 ? -0.02 : 0.03;
            float d = min(length(vec2(vLocal.x - at.x, y - low)), length(vec2(vLocal.x - at.y, y - low)));
            if (d < r) discard;
            if (d < r + 0.045) { albedo = vec3(0.02); }
        }
        if (kind == 39) {}
        else if (kind == 36) {                                         // panes, with a post here and there
            float len = max(vSize.x, vSize.z), u = (vSize.x > vSize.z ? vLocal.x : vLocal.z) + len * 0.5, n = max(1.0, floor(len / 1.5 + 0.5)), f = abs(fract(u / len * n + 0.5) - 0.5) * len / n;
            float post = len > 2.0 && abs(vSize.x > vSize.z ? vLocalN.z : vLocalN.x) > 0.5 ? smoothstep(0.045, 0.035, f) : 0.0;
            albedo = mix(vec3(0.014, 0.018, 0.020), vec3(0.03), post);
            rough = mix(0.04, 0.5, post);
        } else if (kind == 37) {                                  // bare dark parts below
            float grit = texture(noiseTex, vLocal.xy * 0.5 + vLocal.zx * 0.37 + off).r;
            albedo = mix(albedo, vec3(0.125, 0.105, 0.082), clamp(smoothstep(1.4, 0.3, vWorld.y) * grit, 0.0, 0.6));
            rough = 0.72;
        } else if (kind == 38) {
            float e = (max(vSize.x, vSize.z) * 0.5 - abs(vSize.x > vSize.z ? vLocal.x : vLocal.z)), on = smoothstep(0.34, 0.33, e), bowl = smoothstep(0.068, 0.060, length(vec2(mod(e, 0.17) - 0.085, vLocal.y)));
            bool red = vTint.r > vTint.g * 3.0;
            albedo = mix(vec3(0.02), red ? mix(vec3(0.30, 0.01, 0.01), vec3(0.45, 0.012, 0.012), bowl) : mix(vec3(0.07), vec3(0.72), bowl), on);
            metal = red ? 0.0 : 0.8 * bowl * on;
            rough = mix(0.5, 0.06, on);
            lamp = vTint.rgb * on;
        } else if (kind == 28 || (kind >= 33 && kind < 39)) {                           // body, roof, and paint on anything else
            float near = 1.0 - smoothstep(3.0, 9.0, dist);
            // Small bright flakes in the colour coat, and a clear coat with a skin like an orange.
            if (near > 0.0) { albedo *= 1.0 + near * 0.13 * (hash21(floor(vLocal.xy * 700.0) + floor(vLocal.z * 700.0) * 3.1) - 0.5); N = normalize(N + near * 0.012 * (vec3(vnoise(vLocal.xz * 160.0 + vLocal.y * 90.0), vnoise(vLocal.xy * 160.0), vnoise(vLocal.zy * 160.0)) - 0.5)); }
            albedo *= mix(1.12, 0.72, pow(1.0 - abs(dot(N, V)), 2.0));
            if (kind == 28) carSkin(c * vec3(4.3, 0.38, 1.80) + vec3(0.0, 0.86, 0.0), vLocalN, dist, int(vMisc.x + 0.5), albedo, rough, metal, N);
            else if (kind == 33) {
                vec3 p = c * vec3(2.1, 0.08, 1.52) + vec3(-0.25, 1.53, 0.0);
                if (p.y < 1.055 || (p.y < 1.42 && abs(p.x + 0.33) < 0.20)) { albedo = vec3(0.015); rough = 0.35; }          // rubber at the foot of the windows, and the middle pillar
            } else {
                float grit = texture(noiseTex, vLocal.xy * 0.4 + vLocal.z * 0.3 + off).r, dirt = clamp(smoothstep(1.5, 0.4, vWorld.y) * grit * 0.9 + 0.10 * grit, 0.0, 0.7);
                vec3 e = vSize.xyz * 0.5 - abs(vLocal);
                float worn = smoothstep(0.03, 0.0, e.x + e.y + e.z - max(e.x, max(e.y, e.z)) - vRound * 0.6) * smoothstep(0.60, 0.72, grit) * 0.7;
                albedo = mix(mix(albedo, vec3(0.155, 0.128, 0.098), dirt), vec3(0.16, 0.15, 0.14), worn);
                rough = mix(0.16, 0.8, max(dirt, worn));
                bool desert = vTint.b < vTint.r * 0.65 && vTint.g > vTint.r * 0.6;
                vec3 coat = desert ? camouflage(vLocal + vec3(off * 9.0, 0.0, off * 5.0), 0.62) * (vTint.r / 0.42) : vTint.rgb;
                if (vMisc.x > 20.5 && vMisc.x < 22.5) {           // heavy machines: dull army paint or glossy machine paint, dusty where it faces up, muddy low down
                    vec3 wp = vLocal;
                    float a = texture(noiseTex, wp.xz * 0.35 + wp.y * 0.21 + off).r, b = texture(noiseTex, vec2(wp.x + wp.z, wp.y) * 1.7 + off).r;
                    bool dull = vMisc.x < 21.5;
                    float dust = clamp(N.y * 0.5 + 0.1, 0.0, 1.0) * smoothstep(0.35, 0.8, a) * 0.55 + smoothstep(1.3, 0.3, vWorld.y) * 0.3 * b;
                    albedo = coat * (0.86 + 0.28 * a) * (1.0 - 0.22 * smoothstep(0.6, 0.85, b));
                    albedo = mix(albedo, vec3(0.20, 0.17, 0.125), dust * (dull ? 0.8 : 0.45) * step(0.03, vTint.g));
                    rough = mix(dull ? 0.62 : 0.26, 0.9, dust);
                } else if (vMisc.x > 19.5) {                             // the skin of an aircraft: sheets with joints and rivets, and streaks that the wind drew
                    bool above = abs(vLocalN.y) > 0.72;
                    vec2 q = above ? vLocal.xz : vLocal.xy, step2 = above ? vec2(0.95, 1.25) : vec2(1.15, 0.72), g = q / step2 + vec2(0.31, 0.5), e2 = (0.5 - abs(fract(g) - 0.5)) * step2;
                    vec2 px = vec2(length(vec2(dFdx(q.x), dFdy(q.x))), length(vec2(dFdx(q.y), dFdy(q.y))));
                    float joint = max(smoothstep(0.005 + px.x, 0.002, e2.x) * min(1.0, 0.007 / max(px.x, 0.002)), smoothstep(0.005 + px.y, 0.002, e2.y) * min(1.0, 0.007 / max(px.y, 0.002)));
                    vec2 rv = vec2(abs(fract(q.y / 0.07) - 0.5) * 0.07, abs(fract(q.x / 0.07) - 0.5) * 0.07);
                    float rivet = max(smoothstep(0.007, 0.004, length(vec2(e2.x - 0.028, rv.x))), smoothstep(0.007, 0.004, length(vec2(e2.y - 0.028, rv.y)))) * (1.0 - smoothstep(2.0, 6.0, dist));
                    float streak = texture(noiseTex, vec2(q.x * 0.05, q.y * 1.7) + off).r;
                    albedo = coat * mix(1.12, 0.80, pow(1.0 - abs(dot(N, V)), 2.0)) * (0.965 + 0.05 * hash21(floor(g) + 3.0)) * (1.0 - 0.16 * smoothstep(0.55, 0.85, streak));
                    albedo *= 1.0 - 0.45 * joint - 0.22 * rivet;
                    rough = (desert ? 0.55 : 0.24) + 0.16 * streak;
                }
                if (vMisc.x > 4.5 && vMisc.x < 6.5) cabSkin(vMisc.x < 5.5, albedo, rough, metal);
            }
        } else if (kind == 32) {                                  // wheel
            float r = length(c.xz), y = abs(c.y), a = atan(c.z, c.x);
            if (r > 0.347) {
                float tread = step(0.478, r) * max(step(0.62, fract(a * 9.55 + y * 2.0)), 1.0 - smoothstep(0.0, 0.05, abs(y - 0.16)));
                float ring = (1.0 - smoothstep(0.0, 0.006, abs(r - 0.405))) + 0.7 * step(0.55, hash21(floor(vec2(a * 26.0, r * 120.0)))) * step(0.42, r) * step(r, 0.445) * step(0.35, fract(a * 0.477));
                albedo = vec3(0.030, 0.029, 0.028) * (1.0 - 0.75 * tread) * (1.0 + 0.5 * ring * step(0.3, y));
                albedo = mix(albedo, vec3(0.13, 0.11, 0.088), 0.35 * smoothstep(0.44, 0.5, r) * texture(noiseTex, c.xz * 1.7 + off).r);
                rough = 0.88;
            } else if (y < 0.13) {                                // behind the spokes: a brake disc in the dark
                float disc = step(0.09, r) * step(r, 0.245);
                albedo = mix(vec3(0.012), vec3(0.30), disc); metal = disc; rough = mix(0.9, 0.35, disc);
            } else { albedo = vec3(0.52, 0.53, 0.55) * smoothstep(0.08, 0.30, y); metal = 0.9; rough = 0.27; if (r < 0.03) albedo *= 0.2; }
        } else {                                                  // lamps behind clear plastic
            float h = abs(c.z) * 1.6, y = c.y * 0.13 + 0.90;
            rough = 0.05;
            if (kind == 30) {
                vec2 q0 = vec2(h - 0.56, y - 0.632), q1 = vec2(h - 0.70, y - 0.640);
                float bowl = max(smoothstep(0.050, 0.044, length(q0)), smoothstep(0.050, 0.044, length(q1))), eye = max(smoothstep(0.026, 0.022, length(q0)), smoothstep(0.026, 0.022, length(q1)));
                albedo = mix(vec3(0.05, 0.052, 0.055), vec3(0.55), bowl) * (1.0 - 0.5 * eye);
                metal = 0.8 * bowl * (1.0 - eye);
                lamp = vec3(1.0, 0.95, 0.85) * (0.15 + bowl);
                albedo += vec3(0.75) * smoothstep(0.016, 0.010, abs(y - 0.582));
            } else {
                float cellular = 0.72 + 0.28 * step(0.5, fract(h * 42.0)) * step(0.4, fract(y * 42.0));
                albedo = mix(vec3(0.34, 0.008, 0.008) * cellular, vec3(0.42, 0.40, 0.38), smoothstep(0.004, 0.0, abs(y - 0.82) - 0.018));
                lamp = vec3(1.0, 0.03, 0.02);
            }
        }
        if (kind != 30 && kind != 31 && kind != 38) lamp = albedo;
        det.w = 1.0;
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
        else { gr = cover(land.b * 0.72, patchy) * (layer == 8.0 ? 0.32 : 1.0); pa = 0.0; sa = cover(land.r * (layer == 8.0 ? 0.40 : 0.55), 1.0 - patchy) * (layer == 8.0 ? 0.55 : 1.0); if (layer == 8.0) gr *= 1.0 - smoothstep(0.0, 0.15, land.g); }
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
        if (wild && land.g > 0.01) {                                         // ash and cinders of the volcano, black with a touch of rust
            float cinder = cover(land.g, 0.6 * patchy + 0.4 * texture(noiseTex, vWorld.xz * 0.05).r);
            vec3 black = mix(vec3(0.030, 0.028, 0.028), vec3(0.085, 0.045, 0.032), smoothstep(0.52, 0.75, texture(noiseTex, vWorld.zx * 0.017 + vWorld.y * 0.01).r)) * (0.55 + 1.1 * alb.a);
            albedo = mix(albedo, black, cinder);
            gr *= 1.0 - cinder;
        }
        // Rock comes through where it is steep.
        float steep = wild ? smoothstep(0.86, 0.76, geoN.y + 0.16 * (patchy - 0.5)) * smoothstep(0.985, 0.95, geoN.y) : 0.0;
        if (woods) {
            float crowns = texture(noiseTex, (vWorld.xz + vec2(1.1, -0.9) * vWorld.y) * 0.055).r, where = smoothstep(0.40, 0.50, texture(noiseTex, (vWorld.xz + vec2(0.8, 0.6) * vWorld.y) * 0.0043).r + 0.25 * (crowns - 0.5));
            albedo = mix(albedo, vec3(0.034, 0.058, 0.022) * (0.35 + 1.5 * crowns), where);
            steep = 0.0;
        }
        if (steep > 0.0) albedo = mix(albedo, mix(mix(vec3(0.24, 0.23, 0.21), redRock(vWorld), smoothstep(0.1, 0.5, land.r) * step(vWorld.z, 60.0)), vec3(0.075, 0.066, 0.063), wild ? land.g : 0.0) * (0.55 + 0.8 * alb.a), steep);
        land.g *= 1.0 - 0.8 * steep;
        float loose = max(gr, sa) * (1.0 - steep);
        N = normalize(mix(N, normalize(geoN + vec3(laid.x * 2.0 - 1.0, 0.0, laid.y * 2.0 - 1.0) * (1.0 - 0.6 * away)), loose));
        rough = mix(rough, 0.95, loose);
        matt = loose;
        det.w = mix(det.w, laid.w, loose);
        metal = 0.0;
        lamp = albedo;
    }
    if (vSize.w > 15.0 && !water && !lava && !snowy && !strata && !wild && !plant && !car) {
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
            // Windows sit a hand deep in the wall, and there are rooms behind them.
            vec3 lv = rotate(vec4(-vRot.xyz, vRot.w), -V);                    // the way one looks, seen from the building
            vec2 go = vec2(alongX ? lv.x : lv.z, lv.y) / max(abs(alongX ? lv.z : lv.x), 0.08);
            float deep = curtain ? 0.03 : 0.17, nearby = 1.0 - smoothstep(60.0, 160.0, dist);
            vec2 t2 = t + go * deep * nearby;
            vec2 lo = smoothstep(pane.xy - aa, pane.xy + aa, t), hi = vec2(1.0) - smoothstep(pane.zw - aa, pane.zw + aa, t), lo2 = smoothstep(pane.xy - aa, pane.xy + aa, t2), hi2 = vec2(1.0) - smoothstep(pane.zw - aa, pane.zw + aa, t2);
            float hole = lo.x * lo.y * hi.x * hi.y, win = hole * lo2.x * lo2.y * hi2.x * hi2.y, h = hash21(id + off * 131.0 + size), h2 = hash21(id * 1.7 + 9.0 + size);
            if (curtain) albedo *= 0.55;
            else {                                                            // sill and lintel, and the shadow in the hole
                float ledge = lo.x * hi.x * smoothstep(pane.y - 0.10 - aa.y, pane.y - 0.10 + aa.y, t.y) * (1.0 - lo.y);
                albedo = mix(albedo, albedo * 1.22 + 0.02, ledge);
                albedo *= 1.0 - 0.45 * (1.0 - hole) * smoothstep(0.45, 0.0, pane.y - 0.10 - t.y) * step(t.y, pane.y - 0.10) * texture(noiseTex, vec2(q.x * 0.9, q.y * 0.05)).r * 1.4 * lo.x * hi.x;
                albedo = mix(albedo, albedo * mix(0.42, 0.75, step(t2.y, pane.y)), hole * (1.0 - win));
            }
            vec2 in2 = t2 - pane.xy, ps = pane.zw - pane.xy;
            float bar = min(min(in2.x, ps.x - in2.x), min(in2.y, ps.y - in2.y)), mid = curtain ? 9.0 : min(abs(in2.x - ps.x * 0.5), abs(in2.y - ps.y * 0.72)), frame = curtain ? 0.0 : 1.0 - smoothstep(0.045 - aa.x, 0.045 + aa.x, min(bar, mid + 0.015));
            // The room: a box as wide as the cell and four metres deep, met by the line of sight.
            vec3 room = vec3(cell, 4.0), ro = vec3(t2, 0.0), rd = vec3(go, 1.0);
            vec3 far3 = (step(vec3(0.0), rd) * room - ro) / (abs(rd) + 1e-4) * sign(rd + 1e-5);
            float s0 = min(far3.x, min(far3.y, far3.z)); vec3 at3 = ro + rd * s0;
            vec3 wallc = mix(vec3(0.50, 0.46, 0.40), vec3(0.34, 0.40, 0.44), h2);
            vec3 inroom = s0 == far3.y ? (rd.y > 0.0 ? vec3(0.62) : vec3(0.16, 0.12, 0.09)) : wallc * (s0 == far3.x ? 0.75 : 1.0);
            if (s0 == far3.z) inroom *= 1.0 - 0.6 * step(abs(at3.x - cell.x * (0.25 + 0.5 * h)), 0.55) * step(at3.y, 1.0 + 1.1 * h2);     // something stands at the back wall
            inroom *= exp(-at3.z * 0.55) * 0.30;
            float blind = h > 0.55 ? 0.15 + 0.75 * fract(h * 17.0) : 0.0, hangs = curtain ? 0.0 : step(ps.y * (1.0 - blind), in2.y) * step(0.0, blind - 0.01);
            inroom = mix(inroom, mix(vec3(0.42, 0.40, 0.36), wallc, 0.3) * (0.75 + 0.25 * step(0.35, fract(in2.y * 14.0))) * 0.62, hangs);
            vec3 daylight = skyLight(geoN) / PI + F.sunColor.rgb * max(dot(geoN, F.sun.xyz), 0.0) / PI * 0.35;
            float shown = win * (1.0 - frame);
            seen = inroom * daylight * shown * (curtain ? vTint.rgb * 0.7 : vec3(1.0));
            albedo = mix(albedo, curtain ? vTint.rgb * (0.85 + 0.3 * h) : vec3(0.012), win);
            albedo = mix(albedo, vec3(0.62, 0.61, 0.58) * mix(0.25, 1.0, step(0.5, hash21(size))), win * frame);
            metal = mix(metal, curtain ? 0.62 : 0.0, shown);
            rough = mix(rough, 0.06, shown);
            N = normalize(mix(N, geoN + 0.010 * (vec3(h, h2, fract(h * 9.0)) - 0.5), win));              // no two panes hang quite the same
            lamp = vec3(1.0, 0.74, 0.42) * shown * step(0.55, fract(h * 7.3)) * (0.35 + 2.4 * dot(inroom, vec3(1.0)));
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
    if (!glass && !car) albedo *= 0.80 + 0.40 * broad;
    if (layer == 0.0) albedo *= 1.0 - 0.22 * smoothstep(0.55, 0.0, vWorld.y) * smoothstep(0.25, 0.75, texture(noiseTex, vWorld.xz * 0.12 + vWorld.y * 0.06).r);

    if (!glass && !car && !wild && !water && !lava && !snowy && !strata && !plant) {
        if (geoN.y > 0.9) {
            if (layer == 8.0 && matt < 0.5) wornRoad(vWorld, dist, albedo, rough, N, det.w);
            else if ((layer == 12.0 || layer == 6.0) && vSize.w < 15.0 && vWorld.y < 0.19 && vSize.y < 0.07) {             // lines on the road, worn off by tyres
                float gone = smoothstep(0.46, 0.60, texture(noiseTex, vWorld.xz * 0.55).r * 0.55 + texture(noiseTex, vWorld.xz * 0.07 + 0.3).r * 0.45);
                albedo = mix(vTint.rgb * 0.86, vec3(0.105, 0.103, 0.098), 0.12 + 0.75 * gone);
                rough = 0.8; metal = 0.0; N = geoN;
            } else if (layer == 0.0 && vWorld.y > 2.5) {                       // flat roofs: gravel, puddle marks and soot
                float mark = texture(noiseTex, vWorld.xz * 0.045).r * 0.6 + texture(noiseTex, vWorld.zx * 0.19 + 0.5).r * 0.4;
                albedo *= mix(0.52, 0.92, smoothstep(0.35, 0.65, mark)) * vec3(0.98, 0.97, 0.94);
            } else if (layer == 0.0 && vWorld.y < 0.35) {                      // pavements: gum, stains, darker joints
                float spot = 0.0;
                if (dist < 30.0) { vec2 g = vWorld.xz * 2.3, gi = floor(g); spot = step(0.86, hash21(gi)) * smoothstep(0.10, 0.07, length(fract(g) - 0.3 - 0.4 * vec2(hash21(gi + 3.0), hash21(gi + 8.0)))); }
                float stain = smoothstep(0.52, 0.76, texture(noiseTex, vWorld.xz * 0.083 + 0.6).r);
                albedo *= (1.0 - 0.45 * spot) * (1.0 - 0.32 * stain) * 0.88;
                albedo = mix(albedo, vec3(0.13, 0.115, 0.095), 0.30 * smoothstep(0.5, 0.75, texture(noiseTex, vWorld.zx * 0.21).r));
            }
        } else if (abs(geoN.y) < 0.3 && (layer == 0.0 || layer == 3.0 || layer == 12.0 || layer == 10.0)) wornWall(vWorld, geoN, dist, vSize.w > 15.0 ? 0.55 : layer == 3.0 ? 0.8 : 1.0, albedo, rough);
    }

    // Craters. The ground around them is scorched and cracked; in them there is earth, darker and full of stones further down, with pieces of the road on the rim.
    if (vMisc.w < -1.5) {
        float deep = texture(fieldTex, landUV(vWorld.xz)).x - vWorld.y, n1 = texture(noiseTex, vWorld.xz * 0.23).r, n2 = texture(noiseTex, vWorld.zx * 1.1 + vWorld.y * 0.7).r;
        vec4 here = texture(landTex, landUV(vWorld.xz));
        vec3 top = mix(vec3(0.085, 0.060, 0.040), vec3(0.42, 0.30, 0.18), smoothstep(0.2, 0.8, here.r)), clay = mix(vec3(0.150, 0.105, 0.068), vec3(0.36, 0.20, 0.11), smoothstep(0.2, 0.8, here.r)), rock = vec3(0.135, 0.128, 0.120);
        float layerAt = deep + 0.5 * (n1 - 0.5);
        albedo = mix(top, clay, smoothstep(0.25, 0.75, layerAt));
        albedo = mix(albedo, rock, smoothstep(1.6, 2.6, layerAt) * 0.8);
        albedo *= (0.55 + 0.9 * alb.a) * (0.65 + 0.7 * n2);
        vec2 g = vWorld.xz * 3.1 + 0.6 * n1, gi = floor(g); vec2 gf = fract(g) - 0.5 - 0.5 * (vec2(hash21(gi + 1.0), hash21(gi + 6.0)) - 0.5);
        float lump = step(0.62, hash21(gi + 3.0)) * smoothstep(0.26, 0.20, max(abs(gf.x + 0.4 * gf.y), abs(gf.y - 0.3 * gf.x)) + 0.12 * n2);
        albedo = mix(albedo, mix(mix(vec3(0.050), top * 0.62, smoothstep(0.2, 0.8, here.r)), rock, smoothstep(0.4, 1.4, deep)) * (0.8 + 0.6 * hash21(gi)), lump);
        albedo *= mix(1.0, 0.42, smoothstep(0.85, 0.55, dugAt(vWorld.xz)) * (0.6 + 0.8 * n1));                // soot on the rim
        rough = 0.95; metal = 0.0;
    } else if (vMisc.w < -0.5) {
        float s = dugAt(vWorld.xz);
        if (s > 0.02) {
            albedo *= 1.0 - 0.70 * smoothstep(0.02, 0.5, s + 0.25 * (texture(noiseTex, vWorld.xz * 0.6).r - 0.5) * step(0.05, s));
            float line = crackLine(vWorld.xz * 0.9);
            if (geoN.y > 0.9 && !wild) albedo *= 1.0 - 0.8 * smoothstep(0.04 * s + 0.01, 0.0, line) * smoothstep(0.02, 0.2, s);
        }
    }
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
    float white = F.air.z * (1.0 - 0.9 * land.r), damp = F.air.y * (1.0 - 0.85 * land.r) * (1.0 - land.g);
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
    float lobe = NoH * NoH * (a2 - 1.0) + 1.0, D = a2 / (PI * lobe * lobe);
    float Vis = 0.5 / mix(2.0 * NoL * NoV, NoL + NoV, a);
    vec3 Fr = f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0);
    float geo = max(dot(geoN, L), 0.0);
    float room = max(0.0, -vMisc.z);        // below zero: lamps in a room light it, and little of the sky gets in
    float shadow = geo > 0.0 || glass ? sunShadow(vWorld, geoN, geo) : 0.0;
    if (room > 0.0) shadow *= smoothstep(95.0, 80.0, dist);        // the shadows end there, and the sun must not shine into the rooms
    vec3 sunSpec = min(D * Vis, 60.0) * Fr;
    vec3 c = (diffuse / PI * (1.0 - Fr) + sunSpec) * F.sunColor.rgb * NoL * shadow;

    // Light from the sky, plus a little bounced off sunlit ground.
    vec3 bounce = vec3(0.17, 0.155, 0.13) * F.sunColor.rgb * max(L.y, 0.0) / PI * max(0.0, 0.5 - 0.5 * N.y) * 0.55;
    c += diffuse * (skyLight(N) / PI + bounce) * ao * (room > 0.0 ? 0.35 : 1.0);
    c += diffuse * vec3(1.0, 0.90, 0.76) * room * (0.72 + 0.28 * N.y) * ao;
    c += diffuse * vec3(0.7, 0.8, 1.0) * F.weather.x * (0.55 + 0.45 * N.y) * ao;
    vec3 R = reflect(-V, N);
    vec2 env = clamp(1.0 - rough * vec2(1.0, 0.62), 0.0, 1.0);
    vec3 Fe = f0 + (max(vec3(1.0 - rough), f0) - f0) * pow(1.0 - NoV, 5.0);
    float specAO = clamp(pow(NoV + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0);
    vec3 refl = textureLod(skyTex, skyUV(R), sqrt(rough) * 6.5).rgb;
    if (R.y < 0.1) refl = mix(refl, (skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI) * vec3(0.17, 0.155, 0.13), smoothstep(0.1, -0.25, R.y));
    c += seen;
    refl = surroundings(R, refl, vWorld, rough);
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
        if (car) { edge = 0.55; fres = max(fres, 0.07); }
        vec3 body = (skyLight(N) / PI + F.sunColor.rgb * NoL * shadow * 0.06) * mix(vec3(0.16, 0.24, 0.21), vec3(0.20, 0.55, 0.42), edge);
        alpha = clamp(mix(0.13, 0.62, edge) + fres, 0.0, 1.0);
        if (water) {
            // The deeper, the bluer and darker; at the edge the ground shows, and foam washes over it.
            vec2 at = vWorld.xz + vec2(520.0, 640.0);
            bool surge = vSize.w > 19.5 && vTint.r > 0.5;                              // the wave: sea outside, mud and foam in the streets
            bool known = all(greaterThan(at, vec2(1.0))) && all(lessThan(at, vec2(1535.0, 1023.0))) && (vSize.w < 19.5 || surge);
            float depth = vSize.w > 19.5 && !surge ? 3.0 : known ? max(0.0, vWorld.y - texture(fieldTex, landUV(vWorld.xz)).x) : 9.0, thick = 1.0 - exp(-depth * 0.55);
            vec3 day = skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI;
            body = seaColor(thick) * day;
            edge = 1.0;
            alpha = mix(mix(0.22, 0.97, thick), 1.0, fres);
            if (known && (surge || vWorld.y < -1.0)) {
                float wash = depth * 2.6 - 0.55 * sin(F.opts.z * 0.7 + 5.0 * texture(noiseTex, vWorld.xz * 0.02).r) + 1.6 * (texture(noiseTex, vWorld.xz * 0.23 + F.opts.z * 0.02).r - 0.5);
                float foam = smoothstep(1.1, 0.1, wash) * smoothstep(0.36, 0.60, texture(noiseTex, vWorld.xz * 0.9 - F.opts.z * 0.03).r + 0.12);
                body = mix(body, vec3(0.72, 0.76, 0.78) * day, foam);
                alpha = max(alpha, foam * 0.9);
            }
            if (vFoam > 0.0) {                                       // fast water is brown with sand, and white where it breaks
                vec3 day = skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI * shadow;
                vec2 q = vWorld.xz * vec2(0.30, 0.085) - F.opts.z * vec2(0.0, 0.55);                    // streaks, down the canyon
                if (surge) q = vWorld.xz * vec2(0.105, 0.075) + vec2(0.5 * texture(noiseTex, vWorld.xz * 0.013).r, 0.24 * vWorld.y + 0.45 * F.opts.z);      // patches that roll inland, and down where the water falls
                float churn = 0.55 * texture(noiseTex, q).r + 0.45 * texture(noiseTex, q * 3.1 + vec2(0.3, 0.1)).r;
                float white = 0.75 * smoothstep(0.30, 1.0, vFoam) * smoothstep(0.44, 0.74, churn + 0.10 * vFoam);
                // Out at sea the wave stays the colour of the sea. On land it has picked up the ground.
                float dirt = surge ? 0.85 * smoothstep(9.0, 4.5, depth) * smoothstep(0.02, 0.12, vFoam) : smoothstep(0.0, 0.25, vFoam);
                body = mix(mix(body, (surge ? vec3(0.17, 0.15, 0.115) : vec3(0.30, 0.19, 0.11)) * day, dirt), (surge ? vec3(0.70, 0.72, 0.71) : vec3(0.62, 0.55, 0.47)) * day, white);
                if (surge) alpha = max(alpha, max(white, 0.96 * dirt));
            }
        }
        if (!water) refl = surroundings(R, refl, vWorld, rough);
        c = refl * fres + sunSpec * F.sunColor.rgb * NoL * shadow + body * (alpha - fres * 0.5) + albedo * vMisc.z * 0.3;
        c += cracked * skyLight(vec3(0, 1, 0)) / PI * 0.8;
        alpha = min(1.0, alpha + cracked * 0.7);
    }
    c = mix(c, air.rgb * alpha, air.a);
    if (any(isnan(c))) c = vec3(0.0);       // one bad pixel would spread through the glow
    oColor = vec4(c, alpha);
}
