// Shared by every shader. The build puts the WebGL 2 header and any #define lines in front.
const float PI = 3.14159265;
layout(std140) uniform Frame {
    mat4 viewProj, invViewProj;
    mat4 shadow[4];
    vec4 splits;        // far distance of each shadow cascade
    vec4 texel;         // world size of one shadow texel per cascade
    vec4 cam;           // xyz position, w near plane; the far plane is in camFwd.w
    vec4 camFwd;
    vec4 sun;           // xyz direction to the sun
    vec4 sunColor;      // rgb irradiance, w exposure
    vec4 screen;        // render width, height, 1/width, 1/height
    vec4 opts;          // x ambient occlusion on, y bloom strength, z time, w shadow map size
    vec4 sh[9];         // sky light as spherical harmonics
} F;
uniform sampler2DArrayShadow shadowMap;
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
uniform ivec4 Pi;               // small per-pass numbers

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
