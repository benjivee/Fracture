// Rain and snow: streaks or flakes in a box that moves along with the eyes. Nothing is stored; every place comes from a number.
out vec2 vUV;
flat out vec4 vColor;
float h1(float n) { return fract(sin(n) * 43758.5453); }
void main() {
    float id = float(gl_InstanceID);
    bool snow = Pi.z == 1;
    vec3 box = vec3(26.0, 16.0, 26.0);
    vec3 at = vec3(h1(id * 1.17 + 0.3), h1(id * 2.31 + 4.1), h1(id * 3.73 + 9.2)) * box + F.fall.xyz;
    if (snow) at.xz += vec2(sin(F.opts.z * 0.9 + id), cos(F.opts.z * 0.7 + id * 1.7)) * 0.35;
    vec3 mid = F.cam.xyz + F.camFwd.xyz * 8.0;
    at = mod(at - mid, box) - box * 0.5 + mid;
    // Under a roof it stays dry.
    vec4 q = F.shadow[3] * vec4(at, 1.0);
    float dry = texture(shadowMap, vec4(q.xy * 0.5 + 0.5, 3.0, q.z * 0.5 + 0.5));
    vec2 c = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    float far = distance(at, F.cam.xyz);
    vec3 along = snow ? cross(normalize(cross(F.camFwd.xyz, vec3(0, 1, 0))), F.camFwd.xyz) : normalize(F.wind.xyz);
    vec3 side = normalize(cross(along, at - F.cam.xyz));
    float wide = max(snow ? 0.012 + 0.012 * h1(id) : 0.006, far * F.screen.w * (snow ? 0.9 : 0.6)), tall = snow ? wide : 0.28 + 0.18 * h1(id * 5.1);
    vec3 p = at + side * c.x * wide + along * c.y * tall;
    vUV = c;
    vec3 light = F.sh[0].rgb * 0.282095 / PI * (snow ? 1.5 : 1.25) + F.sunColor.rgb * 0.05 + vec3(0.7, 0.8, 1.0) * F.weather.x;
    float a = (snow ? 0.85 * smoothstep(1.2, 3.0, far) : 0.48 * smoothstep(0.5, 1.6, far)) * smoothstep(15.0, 9.0, far) * (dry > 0.5 ? 1.0 : 0.0);
    vColor = vec4(light, a);
    gl_Position = a > 0.0 ? F.viewProj * vec4(p, 1.0) : vec4(2.0, 2.0, 2.0, 1.0);
}
