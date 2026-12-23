// A small repeating picture of soft noise, cheaper to read than to work out for every pixel.
in vec2 vUV;
out vec4 oColor;
float tile(vec2 p, float f) {
    vec2 i = floor(p), t = fract(p); t = t * t * (3.0 - 2.0 * t);
    return mix(mix(hash21(mod(i, f)), hash21(mod(i + vec2(1, 0), f)), t.x), mix(hash21(mod(i + vec2(0, 1), f)), hash21(mod(i + 1.0, f)), t.x), t.y);
}
void main() {
    float s = 0.0, a = 0.5, f = 16.0;
    for (int k = 0; k < 4; ++k) { s += a * tile(vUV * f, f); f *= 2.0; a *= 0.5; }
    oColor = vec4(s / 0.9375);
}
