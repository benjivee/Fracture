#version 460
layout(location = 1) in vec3 vNormal;
layout(location = 0) out vec4 oNormal;
void main() { oNormal = vec4(normalize(vNormal) * 0.5 + 0.5, 1.0); }
