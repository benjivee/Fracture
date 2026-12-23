#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 1, binding = 0) uniform sampler2D src;
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oColor;
void main() {
    vec2 t = 1.0 / vec2(textureSize(src, 0));
    vec3 c = vec3(0);
    if (P.i.x == 0) {                        // shrink
        c = textureLod(src, vUV, 0.0).rgb * 0.25;
        const vec2 o[8] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(1, 1), vec2(-2, 0), vec2(2, 0), vec2(0, -2), vec2(0, 2));
        for (int i = 0; i < 8; ++i) c += min(textureLod(src, vUV + o[i] * t, 0.0).rgb, vec3(400.0)) * (i < 4 ? 0.125 : 0.0625);
    } else {                                 // spread back up, added to the larger image
        for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x)
            c += textureLod(src, vUV + vec2(x, y) * t, 0.0).rgb * float((2 - abs(x)) * (2 - abs(y))) / 16.0;
        c *= 0.62;
    }
    oColor = vec4(c, 1.0);
}
