//SKY_SHARED
in vec2 vUV;
out vec4 oColor;
void main() { oColor = vec4(skyRadiance(skyDir(vUV), F.sun.xyz) * 20.0 + vec3(0.004, 0.006, 0.012), 1.0); }
