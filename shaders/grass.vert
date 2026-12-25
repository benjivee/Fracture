// Grass around the camera: a square lattice of tufts that stays in place while the camera moves over it. Each blade is three triangles and a tip.
out vec3 vWorld;
out vec3 vNormal;
out vec3 vColor;
out float vUp;
const vec2 kBlade[9] = vec2[9](vec2(-1, 0), vec2(1, 0), vec2(-0.75, 0.5), vec2(-0.75, 0.5), vec2(1, 0), vec2(0.75, 0.5), vec2(-0.75, 0.5), vec2(0.75, 0.5), vec2(0, 1));
void main() {
    // Pi: x tufts along one side, y blades in a tuft, z distance between tufts in centimetres
    int side = Pi.x; float step_ = float(Pi.z) * 0.01, reach = float(side) * step_ * 0.5;
    vec2 middle = F.cam.xz + normalize(F.camFwd.xz + vec2(1e-4)) * reach * 0.62;
    vec2 cell = floor(middle / step_) + vec2(gl_InstanceID % side, gl_InstanceID / side) - float(side / 2);
    int blade = gl_VertexID / 9; vec2 k = kBlade[gl_VertexID % 9];
    vec2 h = vec2(hash21(cell), hash21(cell + 71.3)), b = vec2(hash21(cell + float(blade) * 13.7 + 3.1), hash21(cell - float(blade) * 9.1 - 5.3));
    vec2 at = (cell + 0.15 + 0.7 * h) * step_, root = at + (b - 0.5) * step_ * 1.25;
    gl_Position = vec4(0.0, 0.0, -9.0, 1.0); vWorld = vNormal = vColor = vec3(0.0); vUp = 0.0;     // not drawn, unless grass grows here
    vec2 uv = landUV(root), inside = (root + vec2(520.0, 640.0));
    if (any(lessThan(inside, vec2(1.0))) || any(greaterThan(inside, vec2(1535.0, 1023.0)))) return;
    float grows = texelFetch(fieldTex, ivec2(inside), 0).y;
    if (grows < 0.25 || dugAt(root) > 0.35) return;
    vec4 land = textureLod(landTex, uv, 0.0);
    float lush = max(land.b, step(0.75, grows)), patchy = patchiness(root), thick = cover(lush, patchy);
    thick *= 1.0 - smoothstep(0.15, 0.5, land.a + 0.35 * (patchy - 0.5));
    thick *= 1.0 - cover(land.r, 1.0 - patchy);
    float white = max(F.air.z * (1.0 - 0.9 * land.r), land.g * 1.1);
    thick *= 1.0 - smoothstep(0.35, 0.9, white);
    if (thick < 0.15 + 0.7 * b.x) return;
    float far = distance(root, F.cam.xz), edge = 1.0 - smoothstep(reach * 1.05, reach * 1.5, far + reach * 0.25 * h.x);
    if (edge < 0.05) return;
    float y = textureLod(fieldTex, inside / vec2(1536.0, 1024.0), 0.0).x;
    float tall = (grows > 0.75 ? 0.14 : 0.30) * (0.55 + 0.75 * b.y) * (0.7 + 0.7 * textureLod(noiseTex, root * 0.05, 0.0).r) * edge * (0.6 + 0.4 * thick);
    float turn = 6.2831853 * fract(b.x * 7.0 + h.y), lean = 0.25 + 0.75 * fract(b.y * 5.0);
    vec2 way = vec2(cos(turn), sin(turn));
    float t = F.opts.z, gust = textureLod(noiseTex, root * 0.02 - normalize(F.wind.xz + vec2(0.01)) * t * 0.035, 0.0).r;
    vec2 bend = way * lean * 0.55 + normalize(F.wind.xz + vec2(0.01)) * F.fall.w * (0.3 + 1.6 * gust) + vec2(sin(t * 2.1 + root.x * 2.0), cos(t * 1.8 + root.y * 2.3)) * 0.05 * (1.0 + F.fall.w * 2.0);
    // Blades turn their flat side to the eye a little and never get thinner than a pixel.
    float wide = max(0.0065 + 0.006 * b.x, far * 0.0013) * (1.0 - 0.15 * k.y);
    vec2 flat_ = normalize(vec2(-way.y, way.x) + normalize(vec2(-(root.y - F.cam.z), root.x - F.cam.x) + 1e-3) * 1.2);
    float up = k.y;
    vec3 p = vec3(root.x, y - 0.02, root.y);
    p.xz += flat_ * k.x * wide + bend * tall * up * up;
    p.y += tall * up * (1.0 - 0.22 * up * dot(bend, bend));
    vWorld = p; vUp = up;
    vNormal = normalize(vec3(way.x * 0.35, 1.0, way.y * 0.35));
    vec3 fresh = mix(vec3(0.085, 0.135, 0.030), vec3(0.185, 0.215, 0.065), b.y * 0.7 + 0.3 * textureLod(noiseTex, root * 0.09, 0.0).r), dry = vec3(0.30, 0.235, 0.105);
    vColor = mix(fresh, dry, clamp(smoothstep(0.02, 0.45, land.r) + step(0.93, h.y) * 0.6, 0.0, 1.0));
    gl_Position = F.viewProj * vec4(p, 1.0);
}
