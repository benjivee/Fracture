const float PI = 3.14159265;
struct Instance {
    vec4 rot;    // quaternion xyzw
    vec4 pos;    // xyz position, w rounded edge size
    vec4 size;   // xyz full size, w texture layer
    vec4 tint;   // rgb tint, w metallic
    vec4 misc;   // x roughness scale, y texture offset, z emissive, w unused
};
layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj, invViewProj;
    mat4 shadow[4];
    vec4 splits;        // far distance of each shadow cascade
    vec4 texel;         // world size of one shadow texel per cascade
    vec4 cam;           // xyz position, w near plane
    vec4 camFwd;
    vec4 sun;           // xyz direction to the sun
    vec4 sunColor;      // rgb irradiance, w exposure
    vec4 screen;        // render width, height, 1/width, 1/height
    vec4 opts;          // x ambient occlusion on, y bloom strength, z time, w shadow map size
    vec4 sh[9];         // sky light as spherical harmonics
} F;
layout(std430, set = 0, binding = 1) readonly buffer Instances { Instance inst[]; };
layout(set = 0, binding = 2) uniform sampler2DArrayShadow shadowMap;
layout(set = 0, binding = 3) uniform sampler2DArray albedoTex;  // rgb colour, a height
layout(set = 0, binding = 4) uniform sampler2DArray detailTex;  // xy normal, z roughness, w cavity
layout(set = 0, binding = 5) uniform sampler2D skyTex;
layout(set = 0, binding = 6) uniform sampler2D depthTex;
layout(set = 0, binding = 7) uniform sampler2D normalTex;
layout(set = 0, binding = 8) uniform sampler2D aoTex;
layout(set = 0, binding = 9) uniform sampler2D hdrTex;
layout(set = 0, binding = 10) uniform sampler2D bloomTex;
layout(push_constant) uniform Push { ivec4 i; vec4 f; } P;

vec3 rotate(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
vec2 skyUV(vec3 d) { return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, acos(clamp(d.y, -1.0, 1.0)) / PI); }
vec3 skyDir(vec2 uv) {
    float a = (uv.x - 0.5) * 2.0 * PI, t = uv.y * PI;
    return vec3(cos(a) * sin(t), cos(t), sin(a) * sin(t));
}
vec3 worldFromDepth(vec2 uv, float depth) {
    vec4 p = F.invViewProj * vec4(uv * 2.0 - 1.0, max(depth, 1e-7), 1.0);
    return p.xyz / p.w;
}
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
float hash21(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) { float s = 0.0, a = 0.5; for (int k = 0; k < 5; ++k) { s += a * vnoise(p); p = p * 2.03 + 17.1; a *= 0.5; } return s; }
