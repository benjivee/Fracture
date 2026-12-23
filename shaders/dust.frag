in vec2 vUV;
flat in vec4 vColor;
flat in float vTurn;
out vec4 oColor;
void main() {
    float d = dot(vUV, vUV);
    if (d > 1.0) discard;
    float n = texture(noiseTex, vUV * 0.16 + vTurn * 1.7).r;
    float a = vColor.a * (1.0 - d) * smoothstep(0.15, 0.85, n + 0.35 * (1.0 - d));
    oColor = vec4(vColor.rgb * a, a);
}
