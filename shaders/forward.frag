#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec3 vLocal;
layout(location = 3) in vec3 vLocalN;
layout(location = 4) flat in int vId;
layout(location = 0) out vec4 oColor;

float sunShadow(vec3 world, vec3 n, float ndl) {
    float dist = dot(world - F.cam.xyz, F.camFwd.xyz);
    int c = dist < F.splits.x ? 0 : dist < F.splits.y ? 1 : dist < F.splits.z ? 2 : 3;
    if (dist > F.splits.w) return 1.0;
    float texel = F.texel[c];
    vec3 p = world + n * texel * (1.2 + 2.2 * (1.0 - ndl));
    vec4 q = F.shadow[c] * vec4(p, 1.0);
    vec2 uv = q.xy * 0.5 + 0.5;
    float px = 1.0 / F.opts.w, spread = clamp(0.022 / texel, 1.0, 2.6);
    float ang = ign(gl_FragCoord.xy) * 6.2831853, sum = 0.0;
    mat2 r = mat2(cos(ang), sin(ang), -sin(ang), cos(ang));
    for (int i = 0; i < 12; ++i) {
        float t = float(i) * 2.3999632, m = sqrt((float(i) + 0.5) / 12.0);
        sum += texture(shadowMap, vec4(uv + r * vec2(cos(t), sin(t)) * m * spread * px, float(c), q.z));
    }
    float fade = smoothstep(F.splits.w * 0.85, F.splits.w, dist);
    return mix(sum / 12.0, 1.0, fade);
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
void main() {
    Instance I = inst[vId];
    bool glass = P.i.y == 1;
    vec3 N = normalize(vNormal), V = normalize(F.cam.xyz - vWorld);
    if (glass && dot(N, V) < 0.0) N = -N;
    vec3 geoN = N;

    // Project the texture from three sides, in metres, so nothing ever stretches.
    vec3 w = pow(abs(normalize(vLocalN)), vec3(8.0)); w /= w.x + w.y + w.z;
    vec3 lp = vLocal * 0.5;                    // one texture tile covers 2 m
    vec3 dx = dFdx(lp), dy = dFdy(lp);
    float off = I.misc.y;
    vec2 shift = vec2(off, 0.0625 + floor(off * 16.0) * 0.125); // centres boards on planks, varies per object
    vec4 alb = vec4(0), det = vec4(0); vec3 bump = vec3(0);
    float layer = I.size.w;
    addAxis(w.x, lp.zy + shift, dx.zy, dy.zy, vec3(0, 0, 1), vec3(0, 1, 0), layer, alb, det, bump);
    addAxis(w.y, lp.zx + shift, dx.zx, dy.zx, vec3(0, 0, 1), vec3(1, 0, 0), layer, alb, det, bump);
    addAxis(w.z, lp.xy + shift, dx.xy, dy.xy, vec3(1, 0, 0), vec3(0, 1, 0), layer, alb, det, bump);
    N = normalize(N + rotate(I.rot, bump) * (glass ? 0.0 : 1.0));

    float bare = (layer == 10.0 || layer == 12.0) ? 1.0 - smoothstep(0.02, 0.10, alb.a) : 0.0; // chipped paint shows rust
    vec3 albedo = mix(alb.rgb * I.tint.rgb, alb.rgb, bare);
    float metal = I.tint.w;
    float rough = clamp(det.z * I.misc.x, 0.045, 1.0);

    // Large, soft variation in world space hides repetition; grime gathers low down.
    float broad = fbm(vWorld.xz * 0.23 + vWorld.y * 0.31);
    if (!glass) albedo *= 0.80 + 0.40 * broad;
    if (layer == 0.0) albedo *= 1.0 - 0.22 * smoothstep(0.55, 0.0, vWorld.y) * smoothstep(0.25, 0.75, fbm(vWorld.xz * 1.9 + vWorld.y));

    float ao = det.w;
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
    c += diffuse * (skyLight(N) / PI + bounce) * ao;
    vec3 R = reflect(-V, N);
    vec2 env = clamp(1.0 - rough * vec2(1.0, 0.62), 0.0, 1.0);
    vec3 Fe = f0 + (max(vec3(1.0 - rough), f0) - f0) * pow(1.0 - NoV, 5.0);
    float specAO = clamp(pow(NoV + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0);
    vec3 refl = textureLod(skyTex, skyUV(R), sqrt(rough) * 6.5).rgb;
    if (R.y < 0.1) refl = mix(refl, (skyLight(vec3(0, 1, 0)) / PI + F.sunColor.rgb * max(L.y, 0.0) / PI) * vec3(0.17, 0.155, 0.13), smoothstep(0.1, -0.25, R.y));
    c += refl * Fe * mix(1.0, env.x, 0.35) * specAO;
    c += albedo * I.misc.z;

    // Haze thickens with distance and thins with height.
    vec3 ray = vWorld - F.cam.xyz;
    float dist = length(ray);
    float fog = 1.0 - exp(-dist * 0.0016 * exp(-max(0.0, 0.5 * (vWorld.y + F.cam.y)) * 0.03));
    vec3 fd = normalize(vec3(ray.x, abs(ray.y) * 0.3 + dist * 0.04, ray.z));
    vec3 fogColor = textureLod(skyTex, skyUV(fd), 2.5).rgb;
    float alpha = 1.0;
    if (glass) {
        float fres = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
        // Thick edges look green, as real glass does.
        vec3 inside = I.size.xyz * 0.5 - abs(vLocal);
        float lo = min(inside.x, min(inside.y, inside.z)), hi = max(inside.x, max(inside.y, inside.z)), second = inside.x + inside.y + inside.z - lo - hi;
        float edge = I.pos.w > 0.0 ? smoothstep(0.016, 0.004, second) : 0.0;
        vec3 body = (skyLight(N) / PI + F.sunColor.rgb * NoL * shadow * 0.06) * mix(vec3(0.16, 0.24, 0.21), vec3(0.20, 0.55, 0.42), edge);
        alpha = clamp(mix(0.13, 0.62, edge) + fres, 0.0, 1.0);
        c = refl * fres + sunSpec * F.sunColor.rgb * NoL * shadow + body * (alpha - fres * 0.5) + albedo * I.misc.z * 0.3;
    }
    c = mix(c, fogColor * alpha, fog);
    if (any(isnan(c))) c = vec3(0.0);       // one bad pixel would spread through the glow
    oColor = vec4(c, alpha);
}
