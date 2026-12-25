in vec3 vWorld;
flat in vec4 vMisc;
void main() { if (cutAway(vMisc.w, vWorld.xz)) discard; }
