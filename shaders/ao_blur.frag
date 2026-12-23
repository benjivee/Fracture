uniform sampler2D srcTex;
in vec2 vUV;
out vec4 oColor;
void main() {
    float z0 = viewDepth(textureLod(depthTex, vUV, 0.0).r), sum = 0.0, w = 0.0;
    for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) {
        vec2 uv = vUV + vec2(x, y) / vec2(textureSize(srcTex, 0));
        float z = viewDepth(textureLod(depthTex, uv, 0.0).r);
        float k = exp(-abs(z - z0) / (0.03 * z0 + 0.02));
        sum += textureLod(srcTex, uv, 0.0).r * k; w += k;
    }
    oColor = vec4(sum / w);
}
