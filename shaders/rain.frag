in vec2 vUV;
flat in vec4 vColor;
out vec4 oColor;
void main() {
    float a = vColor.a * (Pi.z == 1 ? 1.0 - smoothstep(0.4, 1.0, dot(vUV, vUV)) : (1.0 - abs(vUV.x)) * (1.0 - vUV.y * vUV.y));
    oColor = vec4(vColor.rgb * a, a);
}
