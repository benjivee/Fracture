in vec3 vNormal;
out vec4 oColor;
void main() { oColor = vec4(normalize(vNormal) * 0.5 + 0.5, 1.0); }
