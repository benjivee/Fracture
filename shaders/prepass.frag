in vec3 vNormal;
in vec3 vWorld;
flat in vec4 vMisc;
out vec4 oColor;
void main() { if (cutAway(vMisc.w, vWorld.xz)) discard; oColor = vec4(normalize(vNormal) * 0.5 + 0.5, 1.0); }
