#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out float oAO;
void main() {
    float d = textureLod(depthTex, vUV, 0.0).r;
    if (d <= 0.0) { oAO = 1.0; return; }
    vec3 p = worldFromDepth(vUV, d), n = normalize(textureLod(normalTex, vUV, 0.0).xyz * 2.0 - 1.0);
    float viewZ = F.cam.w / d, radius = 0.9;
    float px = min(radius * F.screen.y * 0.8 / viewZ, F.screen.y * 0.22);
    float ang = ign(gl_FragCoord.xy) * 6.2831853, sum = 0.0;
    const int N = 16;
    for (int i = 0; i < N; ++i) {
        float t = (float(i) + 0.5) / float(N), a = ang + float(i) * 2.3999632;
        vec2 uv = vUV + vec2(cos(a), sin(a)) * t * px * F.screen.zw;
        if (any(lessThan(uv, vec2(0))) || any(greaterThan(uv, vec2(1)))) continue;
        float sd = textureLod(depthTex, uv, 0.0).r;
        if (sd <= 0.0) continue;
        vec3 v = worldFromDepth(uv, sd) - p;
        float l2 = dot(v, v);
        sum += max(0.0, dot(v, n) - 0.012 - 0.0012 * viewZ) / (l2 + 0.015) * pow(max(0.0, 1.0 - l2 / (radius * radius)), 2.0) * 0.9;
    }
    oAO = pow(clamp(1.0 - 1.5 * sum / float(N), 0.0, 1.0), 1.25);
}
