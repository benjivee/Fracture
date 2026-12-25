in vec3 vWorld;
in vec3 vOut;
in vec2 vUV;
in float vOpen;
flat in vec4 vTint;
flat in float vLayer;
out vec4 oColor;
//LIGHT
void main() {
    float dist = distance(vWorld, F.cam.xyz);
    vec4 leaf = texture(albedoTex, vec3(vUV, vLayer));
    if (leaf.a < mix(0.50, 0.26, smoothstep(12.0, 70.0, dist))) discard;       // from far away the gaps would eat up the crown
    vec3 N = normalize(vOut), V = (F.cam.xyz - vWorld) / dist, L = F.sun.xyz;
    vec3 albedo = leaf.rgb * leaf.rgb / max(leaf.a, 0.3) * vTint.rgb * 2.3;
    float tone = texture(noiseTex, vWorld.xz * 0.11 + vWorld.y * 0.07).r;
    albedo *= mix(vec3(0.80, 0.85, 0.80), vec3(1.24, 1.12, 0.92), tone);
    // Snow lies on them where there is some.
    vec4 land = texture(landTex, landUV(vWorld.xz));
    float white = max(F.air.z * (1.0 - 0.9 * land.r), land.g * 1.05), lies = min(1.0, white) * smoothstep(0.20, 0.62, N.y * 0.45 + tone * 0.65) * smoothstep(0.45, 0.8, vOpen);
    albedo = mix(albedo, vec3(0.80, 0.83, 0.88), lies * 0.85);
    float shadow = sunShadow(vWorld, L, 0.6), toSun = dot(N, L), wrap = clamp((toSun + 0.45) / 1.45, 0.0, 1.0);
    vec3 sun = F.sunColor.rgb * shadow;
    vec3 c = albedo / PI * sun * wrap * mix(0.55, 1.0, vOpen);
    // Light shines through leaves that are between the eye and the sun, and comes out warmer.
    c += albedo * vec3(1.15, 1.25, 0.45) / PI * sun * (0.18 + pow(clamp(dot(-V, L), 0.0, 1.0), 3.0)) * 1.1 * vOpen * (1.0 - lies);
    vec3 H = normalize(L + V);
    c += sun * 0.035 * pow(clamp(dot(N, H), 0.0, 1.0), 14.0) * vOpen;
    float dark = vOpen * vOpen * (0.62 + 0.38 * smoothstep(-0.6, 0.7, N.y));
    c += albedo * (skyLight(N) / PI + F.sunColor.rgb * max(L.y, 0.0) * vec3(0.030, 0.036, 0.018)) * (0.18 + 0.82 * dark);
    c += albedo * vec3(0.7, 0.8, 1.0) * F.weather.x * 0.7 + albedo * max(0.0, vTint.w);
    oColor = vec4(hazed(c, vWorld), 1.0);
}
