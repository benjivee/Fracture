// Shared by every shader. The build puts the WebGL 2 header and any #define lines in front.
const float PI = 3.14159265;
layout(std140) uniform Frame {
    mat4 viewProj, invViewProj;
    mat4 shadow[5];     // three near ones, one from straight above, and a far one
    vec4 splits;        // how far each of the sun's four shadow maps reaches
    vec4 texel;         // world size of one shadow texel per cascade
    vec4 cam;           // xyz position, w near plane; the far plane is in camFwd.w
    vec4 camFwd;
    vec4 sun;           // xyz direction to the sun, w how much desert dust is in the air here
    vec4 sunColor;      // rgb irradiance, w exposure
    vec4 screen;        // render width, height, 1/width, 1/height
    vec4 opts;          // x ambient occlusion on, y bloom strength, z time, w shadow map size
    vec4 sh[9];         // sky light as spherical harmonics
    vec4 cloud;         // rgb light of a closed cloud layer, w how closed it is
    vec4 air;           // x fog, extra haze per metre; y how wet, z how white the ground is; w clouds, 0 to 1
    vec4 weather;       // x light of lightning, y rain, z snow, w how heavy the clouds are
    vec4 wind;          // xyz velocity of the rain
    vec4 fall;          // xyz how far the rain has come, w how hard the wind blows
} F;
uniform sampler2DArrayShadow shadowMap;  // three for the sun, and one seen from straight above for the rain
uniform sampler2DArray albedoTex;  // rgb colour, a height
uniform sampler2DArray detailTex;  // xy normal, z roughness, w cavity
uniform sampler2D skyTex;
uniform sampler2D depthTex;
uniform sampler2D normalTex;
uniform sampler2D aoTex;
uniform sampler2D hdrTex;
uniform sampler2D bloomTex;
uniform sampler2D cloudTex;
uniform sampler2D noiseTex;
uniform sampler2D landTex;       // what lies on the ground everywhere: sand, snow, grass, paths (climate.h)
uniform sampler2D fieldTex;      // x the height of the ground, or the bottom of the sea; y where grass can grow
uniform sampler2D dugTex;        // above one half: the ground as it was built is gone, see physics/dig.h
uniform ivec4 Pi;               // small per-pass numbers

// The air takes its colour from the region.
vec3 airTint() { return mix(vec3(1.0), vec3(1.26, 1.00, 0.72), 0.75 * F.sun.w); }
float haziness() { return 0.0016 * (1.0 + 1.3 * F.sun.w); }
// The colour of water that is this thick, 0 to 1. The sea beyond the map uses the same.
vec3 seaColor(float thick) { return mix(vec3(0.085, 0.150, 0.130), vec3(0.013, 0.052, 0.072), thick * thick); }
vec2 landUV(vec2 xz) { return (xz + vec2(520.0, 640.0)) / vec2(1536.0, 1024.0); }
float dugAt(vec2 xz) { return textureLod(dugTex, (xz + vec2(324.0, 500.0)) / vec2(1060.0, 794.0), 0.0).r; }
// Below zero, the wear of a thing says what it is to the craters: -1 the ground as it was built, -2 the new ground in them. Each is seen only where the other is not.
// The old ground reaches a little way under the lip of the new, or one could look under it.
bool cutAway(float wear, vec2 xz) { return wear < -0.5 && (wear > -1.5 ? dugAt(xz) > 0.6 : dugAt(xz) <= 0.5); }
// How much of the way to something is lost in extra fog, which lies low: the towers stand out of it.
float fogOver(vec3 ray) {
    float len = length(ray), y0 = F.cam.y * 0.022, y1 = (F.cam.y + ray.y) * 0.022, dy = y1 - y0;
    return 1.0 - exp(-len * F.air.x * (abs(dy) < 0.002 ? exp(-max(y0, 0.0)) : (exp(-y0) - exp(-y1)) / dy));
}
// Something that covers a share `w` of the ground: in patches, whose edges follow the noise. Grass and the ground under it ask the same.
float cover(float w, float noise) { return smoothstep(noise - 0.13, noise + 0.13, w * 1.28 - 0.14); }
float patchiness(vec2 xz) { return clamp((textureLod(noiseTex, xz * 0.017, 0.0).r * 0.45 + textureLod(noiseTex, xz * 0.09, 0.0).r * 0.33 + textureLod(noiseTex, xz.yx * 0.47, 0.0).r * 0.22 - 0.5) * 2.4 + 0.5, 0.0, 1.0); }
vec3 rotate(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
vec2 skyUV(vec3 d) { return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, acos(clamp(d.y, -1.0, 1.0)) / PI); }
vec3 skyDir(vec2 uv) {
    float a = (uv.x - 0.5) * 2.0 * PI, t = uv.y * PI;
    return vec3(cos(a) * sin(t), cos(t), sin(a) * sin(t));
}
vec3 worldFromDepth(vec2 uv, float depth) {
    vec4 p = F.invViewProj * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}
float viewDepth(float d) { return 2.0 * F.cam.w * F.camFwd.w / (F.camFwd.w + F.cam.w - (d * 2.0 - 1.0) * (F.camFwd.w - F.cam.w)); }
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
float hash21(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) { float s = 0.0, a = 0.5; for (int k = 0; k < 5; ++k) { s += a * vnoise(p); p = p * 2.03 + 17.1; a *= 0.5; } return s; }
