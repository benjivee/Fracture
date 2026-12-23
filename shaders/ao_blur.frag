#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D src;
layout(location = 0) in vec2 vUV;
layout(location = 0) out float oAO;
void main() {
    float z0 = F.cam.w / max(textureLod(depthTex, vUV, 0.0).r, 1e-6), sum = 0.0, w = 0.0;
    for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) {
        vec2 uv = vUV + vec2(x, y) * F.screen.zw;
        float z = F.cam.w / max(textureLod(depthTex, uv, 0.0).r, 1e-6);
        float k = exp(-abs(z - z0) / (0.03 * z0 + 0.02));
        sum += textureLod(src, uv, 0.0).r * k; w += k;
    }
    oAO = sum / w;
}
