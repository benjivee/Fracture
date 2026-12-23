#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oColor;
void main() {
    vec3 d = normalize(worldFromDepth(vUV, 1e-5) - F.cam.xyz);
    vec3 c = textureLod(skyTex, skyUV(d), 0.0).rgb;
    float mu = dot(d, F.sun.xyz);
    if (d.y > 0.015) {
        // A thin layer of broken cloud, lit by the sun and the sky.
        vec2 p = d.xz / (d.y + 0.08) * 1.15 + F.opts.z * 0.0035;
        float base = fbm(p + fbm(p * 1.7) * 0.6);
        float cover = smoothstep(0.50, 0.78, base) * smoothstep(0.015, 0.16, d.y);
        float thick = smoothstep(0.50, 0.95, fbm(p + F.sun.xz * 0.12 + fbm(p * 1.7) * 0.6));
        float silver = pow(max(mu, 0.0), 24.0) * (1.0 - thick);
        vec3 lit = F.sunColor.rgb * (0.115 * (1.0 - 0.62 * thick) + 0.22 * silver) + textureLod(skyTex, vec2(0.5, 0.2), 6.0).rgb * 0.75;
        c = mix(c, lit, cover * 0.88);
        c += F.sunColor.rgb * smoothstep(0.99994, 0.99997, mu) * 60.0 * (1.0 - cover);
    }
    oColor = vec4(c, 1.0);
}
