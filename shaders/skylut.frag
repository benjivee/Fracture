#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "sky_shared.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oColor;
void main() { oColor = vec4(skyRadiance(skyDir(vUV), F.sun.xyz) * 20.0 + vec3(0.004, 0.006, 0.012), 1.0); }
