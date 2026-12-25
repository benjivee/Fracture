in vec2 vUV;
out vec4 oColor;
vec3 film(vec3 c) { // ACES-style curve, fitted by Stephen Hill
    c = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777) * c;
    c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);
    return clamp(mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602) * c, 0.0, 1.0);
}
vec3 scene(vec2 uv) { return textureLod(hdrTex, uv, 0.0).rgb; }
float bright(vec3 c) { return sqrt(min(dot(c, vec3(0.3, 0.6, 0.1)) * F.sunColor.w, 1.5)); }
// Softens stair steps by blending along each edge (after Timothy Lottes' FXAA). Works on drawn pixels, not screen pixels.
vec3 smoothed(vec2 uv) {
    vec2 px = 1.0 / vec2(textureSize(hdrTex, 0));
    vec3 m = scene(uv);
    float a = bright(scene(uv + vec2(-0.75, -0.75) * px)), b = bright(scene(uv + vec2(0.75, -0.75) * px));
    float c = bright(scene(uv + vec2(-0.75, 0.75) * px)), d = bright(scene(uv + vec2(0.75, 0.75) * px)), e = bright(m);
    float lo = min(e, min(min(a, b), min(c, d))), hi = max(e, max(max(a, b), max(c, d)));
    if (hi - lo < max(0.03, hi * 0.10)) return m;
    vec2 dir = vec2(c + d - a - b, a + c - b - d);
    float soft = max((a + b + c + d) * 0.03, 0.008);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + soft), -6.0, 6.0) * px;
    vec3 near = 0.5 * (scene(uv - dir / 6.0) + scene(uv + dir / 6.0));
    vec3 far = near * 0.5 + 0.25 * (scene(uv - dir * 0.5) + scene(uv + dir * 0.5));
    float f = bright(far);
    return f < lo || f > hi ? near : far;
}
void main() {
    vec3 c = smoothed(vUV);
    c = mix(c, textureLod(bloomTex, vUV, 0.0).rgb * 0.40, F.opts.y);
    vec2 q = vUV - 0.5;
    if (Pi.x == 0) c *= 1.0 - dot(q, q) * 0.38;               // pieces of the map have to fit together
    c = film(c * F.sunColor.w * vec3(1.035, 1.0, 0.955));           // a camera set for daylight
    float grey = dot(c, vec3(0.25, 0.65, 0.10));
    c = max(vec3(0.0), mix(vec3(grey), c, 0.90));
    c = mix(c * 12.92, 1.055 * pow(max(c, vec3(1e-6)), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
    oColor = vec4(c + (ign(gl_FragCoord.xy) - 0.5) / 255.0, 1.0);
}
