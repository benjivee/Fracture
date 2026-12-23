#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oColor;
vec3 film(vec3 c) { // ACES-style curve, fitted by Stephen Hill
    c = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777) * c;
    c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
    return clamp(mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602) * c, 0.0, 1.0);
}
void main() {
    vec3 c = textureLod(hdrTex, vUV, 0.0).rgb;
    c = mix(c, textureLod(bloomTex, vUV, 0.0).rgb * 0.40, F.opts.y);
    vec2 q = vUV - 0.5;
    c *= 1.0 - dot(q, q) * 0.38;
    c = film(c * F.sunColor.w);
    c = mix(c * 12.92, 1.055 * pow(max(c, vec3(1e-6)), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
    oColor = vec4(c + (ign(gl_FragCoord.xy) - 0.5) / 255.0, 1.0);
}
