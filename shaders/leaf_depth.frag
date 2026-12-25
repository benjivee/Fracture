in vec2 vUV;
flat in float vLayer;
void main() { if (texture(albedoTex, vec3(vUV, vLayer)).a < 0.35) discard; }
