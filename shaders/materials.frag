// Paints every surface texture on the graphics chip at start-up. All patterns tile. One tile is 2 m wide.
uniform ivec4 Pi;                            // x layer, y size
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outDetail;
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
vec2 h22(vec2 p) { return vec2(h21(p), h21(p + 71.7)); }
float n(vec2 uv, vec2 f, float seed) {       // value noise that repeats every tile
    vec2 p = uv * f, i = floor(p), t = fract(p); t = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    #define G(o) h21(mod(i + o, f) + seed)
    return mix(mix(G(vec2(0)), G(vec2(1, 0)), t.x), mix(G(vec2(0, 1)), G(vec2(1, 1)), t.x), t.y);
}
float fb(vec2 uv, vec2 f, int oct, float seed) {
    float s = 0.0, a = 0.5, w = 0.0;
    for (int k = 0; k < oct; ++k) { s += a * n(uv, f, seed + float(k) * 13.7); w += a; f *= 2.0; a *= 0.5; }
    return s / w;
}
vec3 cells(vec2 uv, float f, float seed) {   // nearest, second nearest, cell id
    vec2 p = uv * f, i = floor(p), t = fract(p); float a = 9.0, b = 9.0, id = 0.0;
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) {
        vec2 o = vec2(x, y), c = mod(i + o, f) + seed; float d = length(o + h22(c) - t);
        if (d < a) { b = a; a = d; id = h21(c + 5.3); } else if (d < b) b = d;
    }
    return vec3(a, b, id);
}
struct S { vec3 c; float h; float r; };      // colour, height in millimetres, roughness
S surf(vec2 uv) {
    int L = Pi.x; S s;
    if (L == 0) {                            // concrete
        float big = fb(uv, vec2(3), 5, 1.0), fine = fb(uv, vec2(64), 4, 2.0);
        vec3 pit = cells(uv, 42.0, 3.0); float hole = smoothstep(0.16, 0.05, pit.x) * step(0.72, pit.z);
        vec2 e = abs(fract(uv * 1.0 + 0.5) - 0.5); float seam = smoothstep(0.004, 0.0012, min(e.x, e.y));
        float run = fb(uv, vec2(22, 2), 4, 4.0); s.c = mix(vec3(0.41, 0.402, 0.380), vec3(0.50, 0.49, 0.465), smoothstep(0.25, 0.75, big)) * (0.84 + 0.22 * fine + 0.12 * run);
        s.c *= 1.0 - 0.45 * hole - 0.3 * seam;
        s.h = 2.0 + big * 1.4 + fine * 1.3 - hole * 2.6 - seam * 2.5; s.r = 0.80 + 0.14 * fine;
    } else if (L == 1) {                     // bare steel
        float br = fb(uv, vec2(5, 384), 2, 11.0), big = fb(uv, vec2(4), 5, 12.0), rust = smoothstep(0.62, 0.80, fb(uv, vec2(7), 6, 13.0));
        s.c = mix(vec3(0.50, 0.51, 0.52) * (0.94 + 0.09 * br), vec3(0.24, 0.12, 0.065), rust * 0.75);
        s.h = 2.0 + br * 0.09 + rust * 0.7 * n(uv, vec2(128), 14.0); s.r = 0.30 + 0.09 * br + 0.14 * big + 0.42 * rust;
    } else if (L == 2) {                     // timber boards, grain runs along u
        float b = uv.y * 8.0, id = floor(b), e = min(fract(b), 1.0 - fract(b)); float shift = h21(vec2(id, 4.0));
        vec2 q = vec2(uv.x + shift, uv.y);
        float wave = fb(q, vec2(2, 8), 3, 20.0 + id), ring = fb(vec2(q.x, q.y + wave * 0.045), vec2(3, 96), 4, 21.0), fib = fb(q, vec2(24, 512), 2, 22.0);
        vec3 kn = cells(vec2(q.x, uv.y), 5.0, 23.0); float knot = smoothstep(0.16, 0.02, kn.x) * step(0.75, kn.z);
        float gap = smoothstep(0.030, 0.008, e);
        s.c = mix(vec3(0.30, 0.185, 0.095), vec3(0.60, 0.43, 0.26), smoothstep(0.25, 0.78, ring)) * (0.80 + 0.36 * shift) * (0.86 + 0.26 * fib);
        s.c = mix(s.c, vec3(0.13, 0.07, 0.035), knot * 0.8) * (1.0 - 0.80 * gap);
        s.h = 3.0 + ring * 0.7 + fib * 0.45 - gap * 5.0; s.r = 0.62 + 0.2 * fib;
    } else if (L == 3) {                     // brickwork with mortar
        vec2 g = vec2(9.0, 26.0) * uv; g.x += 0.5 * mod(floor(g.y), 2.0); vec2 id = vec2(mod(floor(g.x), 9.0), floor(g.y)), f = fract(g);
        vec2 e = min(f, 1.0 - f) * vec2(222.0, 77.0); float wob = fb(uv, vec2(48), 3, 30.0) * 3.0;
        float m = smoothstep(4.0, 7.5, min(e.x, e.y) + wob - 1.5), v = h21(id + 31.0), g2 = fb(uv, vec2(96), 4, 32.0);
        vec3 br = mix(vec3(0.30, 0.095, 0.055), vec3(0.50, 0.21, 0.13), v) * (0.72 + 0.55 * g2);
        s.c = mix(vec3(0.46, 0.44, 0.40) * (0.75 + 0.4 * g2), br, m); s.h = m * 5.5 + g2 * 1.8; s.r = 0.86 + 0.1 * g2;
    } else if (L == 4) { s.c = vec3(1); s.h = 1.0; s.r = 0.05; }
    else if (L == 5) {                       // stone
        float big = fb(uv, vec2(4), 6, 50.0), fine = fb(uv, vec2(40), 5, 51.0); vec3 g = cells(uv, 90.0, 52.0);
        float crack = smoothstep(0.045, 0.0, abs(fb(uv, vec2(5), 5, 53.0) - 0.5));
        s.c = mix(vec3(0.27, 0.26, 0.245), vec3(0.50, 0.475, 0.43), big) * (0.70 + 0.6 * g.z * fine + 0.15) * (1.0 - 0.45 * crack);
        s.h = 6.0 + big * 14.0 + fine * 5.0 - crack * 4.0; s.r = 0.78 + 0.15 * fine;
    } else if (L == 6) {                     // moulded plastic
        float g = fb(uv, vec2(180), 2, 60.0), b = fb(uv, vec2(5), 5, 61.0); s.c = vec3(0.86) * (0.92 + 0.12 * b); s.h = 1.0 + g * 0.16; s.r = 0.34 + 0.12 * b + 0.06 * g;
    } else if (L == 7) {                     // rubber
        float g = fb(uv, vec2(220), 2, 70.0), b = fb(uv, vec2(6), 5, 71.0); s.c = vec3(0.038, 0.038, 0.041) * (0.8 + 0.5 * b); s.h = 1.0 + g * 0.35; s.r = 0.74 + 0.16 * b;
    } else if (L == 8) {                     // asphalt
        vec3 a = cells(uv, 120.0, 80.0), b2 = cells(uv, 70.0, 81.0); float big = fb(uv, vec2(3), 5, 82.0);
        float cr = smoothstep(0.012, 0.0, abs(fb(uv, vec2(3), 6, 83.0) - 0.47)) * smoothstep(0.45, 0.6, big);
        s.c = mix(vec3(0.055, 0.055, 0.058), vec3(0.17, 0.165, 0.155), a.z * smoothstep(0.55, 0.2, a.x)) * (0.75 + 0.6 * big) * (1.0 - 0.6 * cr);
        s.h = 3.0 + (1.0 - a.x) * 1.7 + (1.0 - b2.x) * 1.3 - cr * 4.0; s.r = 0.88 - 0.1 * a.z;
    } else if (L == 9) {                     // dry ground with pebbles
        float big = fb(uv, vec2(3), 6, 90.0), f2 = fb(uv, vec2(50), 4, 91.0); vec3 p = cells(uv, 34.0, 92.0); float peb = smoothstep(0.34, 0.22, p.x) * step(0.62, p.z);
        s.c = mix(vec3(0.22, 0.17, 0.115), vec3(0.36, 0.295, 0.21), big) * (0.78 + 0.45 * f2); s.c = mix(s.c, vec3(0.38, 0.36, 0.33) * (0.6 + 0.6 * p.z), peb);
        s.h = 4.0 + big * 5.0 + f2 * 3.0 + peb * 4.0 * (1.0 - p.x * 2.4); s.r = 0.93;
    } else if (L == 10 || L == 12) {         // painted steel, corrugated or flat; height below 0.1 means bare
        float r = fract(uv.x * 7.0), rib = smoothstep(0.08, 0.22, r) * smoothstep(0.62, 0.48, r); if (L == 12) rib = 0.0;
        float b = fb(uv, vec2(4), 6, 100.0), f2 = fb(uv, vec2(60), 3, 101.0), st = fb(uv, vec2(40, 2), 4, 102.0);
        float chip = smoothstep(0.775, 0.80, fb(uv, vec2(9), 6, 103.0) + 0.04 * f2);
        s.c = mix(vec3(0.84) * (0.80 + 0.25 * b) * (0.84 + 0.26 * st), vec3(0.20, 0.095, 0.05) * (0.6 + 0.8 * f2), chip);
        s.h = (L == 10 ? rib * 34.0 : 0.0) + 1.5 + b * 0.35 - chip * 0.6; s.r = mix(0.40 + 0.16 * b + 0.05 * f2, 0.88, chip);
    } else if (L == 11) {                    // hazard stripes
        float d = fract((uv.x + uv.y) * 8.0), w = fb(uv, vec2(24), 5, 110.0); s.c = mix(vec3(0.03), vec3(0.72, 0.46, 0.02), smoothstep(0.49, 0.51, d) * smoothstep(1.0, 0.98, d));
        s.c = mix(s.c, vec3(0.30, 0.28, 0.26), smoothstep(0.60, 0.70, w)); s.h = 1.5 - smoothstep(0.6, 0.7, w) * 0.4; s.r = 0.55 + 0.25 * w;
    } else if (L == 13) {                    // single fired brick
        float b = fb(uv, vec2(7), 5, 130.0), g = fb(uv, vec2(120), 4, 131.0); vec3 p = cells(uv, 90.0, 132.0); float hole = smoothstep(0.2, 0.08, p.x) * step(0.8, p.z);
        s.c = mix(vec3(0.33, 0.11, 0.065), vec3(0.52, 0.225, 0.14), b) * (0.72 + 0.55 * g) * (1.0 - 0.5 * hole); s.h = 2.0 + g * 1.8 + b - hole * 2.0; s.r = 0.9;
    } else if (L == 15) {                    // a meadow from above: blades that lie over each other every which way
        float big = fb(uv, vec2(4), 5, 150.0), h = 0.0, tone = 0.0;
        for (int k = 0; k < 7; ++k) {
            float a = float(k) * 0.4488 + 0.2; vec2 d = vec2(cos(a), sin(a));
            // Whole numbers of turns across the tile keep the edges fitting.
            vec2 m = floor(d * 26.0 + 0.5), q = vec2(-m.y, m.x);
            float along = dot(uv, m) * 0.36, side = dot(uv, q);
            float wob = n(uv, vec2(9), 151.0 + float(k)) * 1.6;
            float id = floor(side + wob), f = fract(side + wob) - 0.5, r = h21(vec2(mod(id, 97.0), float(k)));
            float blade = smoothstep(0.42, 0.05, abs(f)) * smoothstep(0.35, 0.75, n(uv, vec2(38), 160.0 + float(k)) + 0.25 * r);
            float top = blade * (0.45 + 0.55 * r + 0.06 * float(k));
            if (top > h) { h = top; tone = r; }
        }
        s.c = mix(vec3(0.055, 0.050, 0.026), mix(vec3(0.105, 0.165, 0.040), vec3(0.24, 0.27, 0.085), tone), smoothstep(0.02, 0.5, h)) * (0.62 + 0.62 * big);
        s.h = 3.0 + h * 15.0 + big * 4.0; s.r = 0.86;
    } else if (L == 16) {                    // fine sand, blown into ripples
        float big = fb(uv, vec2(2), 5, 170.0), fine = fb(uv, vec2(128), 3, 171.0), w = fb(uv, vec2(3), 3, 172.0);
        float rip = 0.5 + 0.5 * sin(6.2831853 * (uv.y * 14.0 + 1.6 * w + 0.5 * sin(6.2831853 * uv.x))); rip = pow(rip, 1.6) * smoothstep(0.25, 0.65, big + 0.15);
        s.c = mix(vec3(0.40, 0.265, 0.150), vec3(0.57, 0.405, 0.245), 0.35 * big + 0.35 * rip + 0.30 * fine) * (0.88 + 0.24 * fine);
        s.h = 4.0 + rip * 9.0 + big * 5.0 + fine * 1.2; s.r = 0.94;
    } else if (L == 17) {                    // bark, deep furrows upwards
        float w = fb(uv, vec2(6, 3), 4, 180.0), f = fb(vec2(uv.x + 0.05 * w, uv.y), vec2(34, 5), 4, 181.0), fine = fb(uv, vec2(120, 40), 3, 182.0);
        float ridge = smoothstep(0.34, 0.62, f);
        s.c = mix(vec3(0.075, 0.055, 0.040), vec3(0.27, 0.215, 0.165), ridge) * (0.70 + 0.60 * fine); s.h = 2.0 + ridge * 16.0 + fine * 3.0; s.r = 0.95;
    } else if (L >= 18) {                    // sprays of leaves, needles, a palm frond: the height says where there is any
        s.c = vec3(0.0); s.h = 0.0; s.r = 0.6;
        vec2 p = uv * 2.0 - 1.0;
        if (L == 18) for (int i = 0; i < 74; ++i) {
            vec2 r = h22(vec2(float(i), 190.0)), o = (r * 2.0 - 1.0) * 0.86; if (dot(o, o) > 0.80) continue;
            float a = atan(o.y, o.x) + (h21(vec2(float(i), 191.0)) - 0.5) * 2.6, len = 0.115 + 0.075 * h21(vec2(float(i), 192.0));
            vec2 q = p - o; q = vec2(cos(a) * q.x + sin(a) * q.y, -sin(a) * q.x + cos(a) * q.y) / len;
            float w = 0.50 * (1.0 - q.x * q.x) * (1.0 - 0.35 * q.x), in_ = step(abs(q.x), 1.0) * step(abs(q.y), w);
            if (in_ > 0.0) { float t = h21(vec2(float(i), 193.0)), vein = smoothstep(0.07, 0.02, abs(q.y)) + 0.35 * smoothstep(0.10, 0.03, abs(fract(q.x * 4.0 + abs(q.y) * 2.4) - 0.5)); s.c = vec3(0.62, 0.72, 0.34) * (0.62 + 0.62 * t) * (1.0 + 0.22 * vein) * (0.80 + 0.35 * abs(q.y) / max(w, 0.01)); s.h = 40.0; s.r = 0.45 + 0.2 * t; }
        }
        else if (L == 19) for (int i = 0; i < 9; ++i) {         // twigs with needles on both sides
            float a = -1.5707963 + (float(i) - 4.0) * 0.30, l = 1.75 - 0.10 * abs(float(i) - 4.0); vec2 o = vec2(0.0, 0.96), d = vec2(cos(a), sin(a)), q = p - o;
            float u = dot(q, d), v = q.x * -d.y + q.y * d.x; if (u < 0.0 || u > l) continue;
            float comb = abs(fract(u * 19.0 - abs(v) * 13.0) - 0.5), reach = 0.15 * smoothstep(0.0, 0.15, u) * smoothstep(l, l - 0.25, u) + 0.012;
            float on = step(abs(v), reach) * step(comb, 0.30 - 0.10 * abs(v) / reach);
            if (on > 0.0 || abs(v) < 0.012) { s.c = abs(v) < 0.012 ? vec3(0.42, 0.30, 0.18) : vec3(0.46, 0.66, 0.42) * (0.65 + 0.6 * h21(vec2(floor(u * 19.0), float(i)))); s.h = 40.0; s.r = 0.55; }
        }
        else {                               // the frond runs along v, with a rib in the middle
            float l = uv.y, wide = 0.96 * smoothstep(0.0, 0.10, l) * sqrt(max(0.0, 1.0 - l * l * 0.92)), v = abs(p.x);
            float slit = fract(l * 26.0 - v * 5.0), leaf = step(v, wide) * step(slit, 0.74 - 0.35 * v / max(wide, 0.01));
            if (leaf > 0.0 || v < 0.035) { s.c = v < 0.035 ? vec3(0.62, 0.60, 0.34) : vec3(0.58, 0.72, 0.30) * (0.72 + 0.5 * h21(vec2(floor(l * 26.0 - v * 5.0), step(0.0, p.x)))); s.h = 40.0; s.r = 0.42; }
        }
    } else {                                 // woven fabric
        vec2 q = uv * 420.0; float w = sin(q.x * 6.2831853) * sin(q.y * 6.2831853); float b = fb(uv, vec2(9), 4, 140.0);
        s.c = vec3(0.82) * (0.86 + 0.18 * b + 0.05 * w); s.h = 1.0 + b * 3.0 + w * 0.15; s.r = 0.92;
    }
    return s;
}
void main() {
    float px = 1.0 / float(Pi.y); vec2 uv = gl_FragCoord.xy * px;
    S s = surf(uv); float hx = surf(fract(uv + vec2(px, 0))).h, hy = surf(fract(uv + vec2(0, px))).h;
    float mm = 2000.0 * px;                  // millimetres per pixel
    vec2 g = clamp(-vec2(hx - s.h, hy - s.h) / mm, -1.0, 1.0);
    float cav = clamp(1.0 - 0.10 * max(0.0, (hx + hy) * 0.5 - s.h), 0.55, 1.0);
    if (Pi.x >= 18) { g = vec2(0.0); cav = 1.0; }
    float ht = Pi.x >= 18 ? step(20.0, s.h) : (Pi.x == 10 || Pi.x == 12) ? 1.0 - smoothstep(0.5, 0.7, s.r) : clamp(s.h / 32.0, 0.0, 1.0);
    outAlbedo = vec4(sqrt(clamp(s.c, 0.0, 1.0)), ht);
    outDetail = vec4(g * 0.5 + 0.5, s.r, cav);
}
